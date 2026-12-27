/* caspian-browser - WebKitGTK browser for CASPIAN.
 *
 * Tabs keep their web view only while they are near the front. A tab that is
 * not used for a while is "discarded": its page is replaced by a snapshot and
 * the view is destroyed, so its memory is released. Selecting it again loads
 * the same address. The number of live pages is capped (MAX_LIVE).
 */
#include <gtk/gtk.h>
#include <webkit/webkit.h>
#include <string.h>
#include <stdlib.h>

#define MAX_TABS 12
#define MAX_LIVE 3           /* pages kept loaded; the rest are discarded */

typedef struct {
    WebKitWebView *view;     /* NULL while discarded */
    GtkWidget     *page;     /* box that holds the view (or the snapshot) */
    GtkWidget     *button;   /* tab button in the strip */
    GtkWidget     *snap;     /* snapshot image shown while discarded */
    char          *url;
    char          *title;
    gint64         last_used;
} Tab;

static GtkWidget *window, *entry, *tabstrip, *stack, *btn_back, *btn_fwd;
static Tab tabs[MAX_TABS];
static int ntabs = 0, cur = -1;
static WebKitSettings *settings;

static const char *css =
    "window { background: #000000; color: #ffffff; }"
    ".bar { background: #1f1f1f; padding: 6px 8px; }"
    ".nav { background: none; border: none; box-shadow: none; color: #ffffff;"
    "       min-width: 40px; min-height: 40px; font-size: 20px; }"
    ".nav:disabled { color: #555555; }"
    "entry { background: #2b2b2b; color: #ffffff; border: none; border-radius: 20px;"
    "        padding: 8px 16px; min-height: 22px; }"
    ".strip { background: #111111; padding: 0 4px; }"
    ".tab { background: none; border: none; box-shadow: none; color: #9a9a9a;"
    "       border-radius: 0; padding: 8px 12px; }"
    ".tab.active { color: #ffffff; box-shadow: inset 0 -3px 0 #0078d7; }"
    ".addtab { background: none; border: none; box-shadow: none; color: #0078d7;"
    "          font-size: 22px; padding: 4px 14px; }"
    "selection { background-color: #0078d7; color: #ffffff; }";

static void apply_css(void)
{
    GtkCssProvider *p = gtk_css_provider_new();
    gtk_css_provider_load_from_string(p, css);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),
        GTK_STYLE_PROVIDER(p), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(p);
}

static void update_chrome(void);
static void on_title(WebKitWebView *v, GParamSpec *ps, gpointer data);
static void on_uri(WebKitWebView *v, GParamSpec *ps, gpointer data);

/* ---- remember the open tabs -------------------------------------------- */

/* The system may close a background browser when memory runs out: the list of
 * open pages is kept on disk and comes back at the next start. */
static gboolean restoring = FALSE;

static char *tabs_file(void)
{
    return g_build_filename(g_get_user_data_dir(), "caspian-browser", "tabs", NULL);
}

static void save_tabs(void)
{
    if (restoring)
        return;
    GString *s = g_string_new(NULL);
    g_string_append_printf(s, "%d\n", cur);
    for (int i = 0; i < ntabs; i++) {
        char *title = g_strdelimit(g_strdup(tabs[i].title ? tabs[i].title : ""), "\t\n\r", ' ');
        g_string_append_printf(s, "%s\t%s\n", tabs[i].url ? tabs[i].url : "", title);
        g_free(title);
    }
    char *path = tabs_file(), *dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0700);
    g_file_set_contents_full(path, s->str, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0600, NULL);
    g_free(dir);
    g_free(path);
    g_string_free(s, TRUE);
}

/* ---- discard / restore ------------------------------------------------- */

static void on_snapshot(GObject *src, GAsyncResult *res, gpointer data)
{
    Tab *t = data;
    GdkTexture *tex = webkit_web_view_get_snapshot_finish(WEBKIT_WEB_VIEW(src), res, NULL);
    if (tex && t->snap)
        gtk_picture_set_paintable(GTK_PICTURE(t->snap), GDK_PAINTABLE(tex));
    g_clear_object(&tex);
    /* now that the picture is kept, free the page */
    if (t->view) {
        gtk_box_remove(GTK_BOX(t->page), GTK_WIDGET(t->view));
        t->view = NULL;
    }
}

static void discard(int i)
{
    Tab *t = &tabs[i];
    if (!t->view)
        return;
    if (t->url)
        g_free(t->url);
    t->url = g_strdup(webkit_web_view_get_uri(t->view));
    /* keep a picture of the page, shown until the tab is used again */
    if (!t->snap) {
        t->snap = gtk_picture_new();
        gtk_widget_set_hexpand(t->snap, TRUE);
        gtk_widget_set_vexpand(t->snap, TRUE);
        gtk_box_append(GTK_BOX(t->page), t->snap);
    }
    webkit_web_view_get_snapshot(t->view, WEBKIT_SNAPSHOT_REGION_VISIBLE,
                                 WEBKIT_SNAPSHOT_OPTIONS_NONE, NULL, on_snapshot, t);
}

static void restore(int i)
{
    Tab *t = &tabs[i];
    if (t->view)
        return;
    t->view = WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW,
                                           "settings", settings,
                                           "network-session", webkit_network_session_get_default(),
                                           NULL));
    g_signal_connect(t->view, "notify::title", G_CALLBACK(on_title), t);
    g_signal_connect(t->view, "notify::uri", G_CALLBACK(on_uri), t);
    gtk_widget_set_hexpand(GTK_WIDGET(t->view), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(t->view), TRUE);
    gtk_box_append(GTK_BOX(t->page), GTK_WIDGET(t->view));
    if (t->snap) {
        gtk_box_remove(GTK_BOX(t->page), t->snap);
        t->snap = NULL;
    }
    if (t->url && *t->url)
        webkit_web_view_load_uri(t->view, t->url);
}

/* keep at most MAX_LIVE pages loaded: discard the least recently used */
static void enforce_limit(void)
{
    for (;;) {
        int live = 0, victim = -1;
        gint64 oldest = 0;
        for (int i = 0; i < ntabs; i++) {
            if (!tabs[i].view || i == cur)
                continue;
            live++;
            if (victim < 0 || tabs[i].last_used < oldest) {
                victim = i;
                oldest = tabs[i].last_used;
            }
        }
        if (live + (cur >= 0 && tabs[cur].view ? 1 : 0) <= MAX_LIVE || victim < 0)
            break;
        discard(victim);
        /* discard is async for the picture; mark it so we do not pick it again */
        tabs[victim].last_used = G_MAXINT64;
        break;
    }
}

/* ---- tabs -------------------------------------------------------------- */

static void on_title(WebKitWebView *v, GParamSpec *ps, gpointer data)
{
    Tab *t = data;
    const char *title = webkit_web_view_get_title(v);
    g_free(t->title);
    t->title = g_strdup(title && *title ? title : "New tab");
    gtk_button_set_label(GTK_BUTTON(t->button), t->title);
    save_tabs();
    update_chrome();
}

static void on_uri(WebKitWebView *v, GParamSpec *ps, gpointer data)
{
    Tab *t = data;
    (void)v;
    g_free(t->url);
    t->url = g_strdup(webkit_web_view_get_uri(v));
    save_tabs();
    if (cur >= 0 && &tabs[cur] == t)
        update_chrome();
}

static void select_tab(int i)
{
    if (i < 0 || i >= ntabs)
        return;
    restore(i);
    cur = i;
    tabs[i].last_used = g_get_monotonic_time();
    gtk_stack_set_visible_child(GTK_STACK(stack), tabs[i].page);
    for (int k = 0; k < ntabs; k++) {
        if (k == i) gtk_widget_add_css_class(tabs[k].button, "active");
        else        gtk_widget_remove_css_class(tabs[k].button, "active");
    }
    enforce_limit();
    update_chrome();
    save_tabs();
    if (tabs[i].view)
        gtk_widget_grab_focus(GTK_WIDGET(tabs[i].view));
}

static void on_tab_clicked(GtkButton *b, gpointer data)
{
    (void)b;
    select_tab(GPOINTER_TO_INT(data));
}

/* add a tab without loading it */
static void add_tab(const char *url, const char *title)
{
    if (ntabs >= MAX_TABS)
        return;
    Tab *t = &tabs[ntabs];
    memset(t, 0, sizeof(*t));
    t->page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(t->page, TRUE);
    gtk_widget_set_vexpand(t->page, TRUE);
    gtk_stack_add_child(GTK_STACK(stack), t->page);
    t->button = gtk_button_new_with_label(title && *title ? title : "New tab");
    gtk_widget_add_css_class(t->button, "tab");
    g_signal_connect(t->button, "clicked", G_CALLBACK(on_tab_clicked), GINT_TO_POINTER(ntabs));
    gtk_box_append(GTK_BOX(tabstrip), t->button);
    t->url = g_strdup(url ? url : "");
    t->title = g_strdup(title && *title ? title : "New tab");
    ntabs++;
}

static void new_tab(const char *url)
{
    if (ntabs >= MAX_TABS)
        return;
    add_tab(url, NULL);
    select_tab(ntabs - 1);      /* creates the view and loads the address */
}

/* returns TRUE when at least one tab came back */
static gboolean load_tabs(void)
{
    char *path = tabs_file(), *data = NULL;
    gboolean ok = g_file_get_contents(path, &data, NULL, NULL);
    g_free(path);
    if (!ok)
        return FALSE;
    char **lines = g_strsplit(data, "\n", -1);
    restoring = TRUE;
    for (int i = 1; lines[0] && lines[i]; i++) {
        if (!*lines[i])
            continue;
        char **f = g_strsplit(lines[i], "\t", 2);
        add_tab(f[0], f[1]);
        g_strfreev(f);
    }
    int want = lines[0] ? atoi(lines[0]) : 0;
    if (ntabs > 0)
        select_tab(want >= 0 && want < ntabs ? want : 0);
    restoring = FALSE;
    g_strfreev(lines);
    g_free(data);
    return ntabs > 0;
}

/* ---- address bar and navigation ---------------------------------------- */

static char *to_uri(const char *text)
{
    while (*text == ' ') text++;
    if (!*text) return NULL;
    if (strstr(text, "://") || strncmp(text, "about:", 6) == 0)
        return g_strdup(text);
    if (!strchr(text, ' ') && strchr(text, '.'))
        return g_strconcat("https://", text, NULL);
    char *enc = g_uri_escape_string(text, NULL, FALSE);
    char *out = g_strconcat("https://duckduckgo.com/?q=", enc, NULL);
    g_free(enc);
    return out;
}

static void on_entry_activate(GtkEntry *e, gpointer data)
{
    (void)data;
    char *uri = to_uri(gtk_editable_get_text(GTK_EDITABLE(e)));
    if (!uri) return;
    if (cur < 0) new_tab(uri);
    else {
        restore(cur);
        webkit_web_view_load_uri(tabs[cur].view, uri);
    }
    g_free(uri);
    gtk_widget_grab_focus(GTK_WIDGET(tabs[cur].view));
}

static void on_back(GtkButton *b, gpointer d)
{ (void)b; (void)d; if (cur >= 0 && tabs[cur].view) webkit_web_view_go_back(tabs[cur].view); }
static void on_fwd(GtkButton *b, gpointer d)
{ (void)b; (void)d; if (cur >= 0 && tabs[cur].view) webkit_web_view_go_forward(tabs[cur].view); }
static void on_reload(GtkButton *b, gpointer d)
{ (void)b; (void)d; if (cur >= 0) { restore(cur); webkit_web_view_reload(tabs[cur].view); } }
static void on_newtab(GtkButton *b, gpointer d)
{ (void)b; (void)d; new_tab(NULL); gtk_editable_set_text(GTK_EDITABLE(entry), ""); gtk_widget_grab_focus(entry); }

static void update_chrome(void)
{
    gboolean can_b = cur >= 0 && tabs[cur].view && webkit_web_view_can_go_back(tabs[cur].view);
    gboolean can_f = cur >= 0 && tabs[cur].view && webkit_web_view_can_go_forward(tabs[cur].view);
    gtk_widget_set_sensitive(btn_back, can_b);
    gtk_widget_set_sensitive(btn_fwd, can_f);
    if (cur >= 0 && !gtk_widget_has_focus(entry)) {
        const char *u = tabs[cur].url ? tabs[cur].url : "";
        gtk_editable_set_text(GTK_EDITABLE(entry), strcmp(u, "about:blank") == 0 ? "" : u);
    }
}

static GtkWidget *nav_button(const char *glyph, GCallback cb)
{
    GtkWidget *b = gtk_button_new_with_label(glyph);
    gtk_widget_add_css_class(b, "nav");
    g_signal_connect(b, "clicked", cb, NULL);
    return b;
}

/* Back (sent by the shell as Escape): previous page, else go to Start */
static gboolean on_key(GtkEventControllerKey *c, guint keyval, guint code,
                       GdkModifierType mods, gpointer window)
{
    (void)c; (void)code; (void)mods;
    if (keyval != GDK_KEY_Escape)
        return FALSE;
    if (ntabs > 0 && tabs[cur].view && webkit_web_view_can_go_back(tabs[cur].view))
        webkit_web_view_go_back(tabs[cur].view);
    else
        gtk_window_minimize(GTK_WINDOW(window));
    return TRUE;
}

static void activate(GtkApplication *app, gpointer d)
{
    (void)d;
    apply_css();
    window = gtk_application_window_new(app);
    GtkEventController *keys = gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), window);
    gtk_widget_add_controller(GTK_WIDGET(window), keys);
    gtk_window_set_title(GTK_WINDOW(window), "Browser");
    gtk_window_set_default_size(GTK_WINDOW(window), 480, 800);

    /* small-device memory: cap the network session, software rendering */
    WebKitMemoryPressureSettings *mp = webkit_memory_pressure_settings_new();
    webkit_memory_pressure_settings_set_memory_limit(mp, 200);
    webkit_network_session_set_memory_pressure_settings(mp);
    webkit_memory_pressure_settings_free(mp);

    settings = webkit_settings_new();
    webkit_settings_set_hardware_acceleration_policy(settings, WEBKIT_HARDWARE_ACCELERATION_POLICY_NEVER);
    webkit_settings_set_enable_javascript(settings, TRUE);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child(GTK_WINDOW(window), root);

    GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_add_css_class(bar, "bar");
    btn_back = nav_button("‹", G_CALLBACK(on_back));
    btn_fwd = nav_button("›", G_CALLBACK(on_fwd));
    GtkWidget *btn_re = nav_button("↻", G_CALLBACK(on_reload));
    entry = gtk_entry_new();
    gtk_widget_set_hexpand(entry, TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Search or address");
    g_signal_connect(entry, "activate", G_CALLBACK(on_entry_activate), NULL);
    gtk_box_append(GTK_BOX(bar), btn_back);
    gtk_box_append(GTK_BOX(bar), btn_fwd);
    gtk_box_append(GTK_BOX(bar), btn_re);
    gtk_box_append(GTK_BOX(bar), entry);
    gtk_box_append(GTK_BOX(root), bar);

    GtkWidget *strip_scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(strip_scroll), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
    tabstrip = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_widget_add_css_class(tabstrip, "strip");
    GtkWidget *plus = gtk_button_new_with_label("+");
    gtk_widget_add_css_class(plus, "addtab");
    g_signal_connect(plus, "clicked", G_CALLBACK(on_newtab), NULL);
    GtkWidget *strip_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_append(GTK_BOX(strip_row), strip_scroll);
    gtk_box_append(GTK_BOX(strip_row), plus);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(strip_scroll), tabstrip);
    gtk_widget_set_hexpand(strip_scroll, TRUE);
    gtk_box_append(GTK_BOX(root), strip_row);

    stack = gtk_stack_new();
    gtk_widget_set_vexpand(stack, TRUE);
    gtk_box_append(GTK_BOX(root), stack);

    /* CASPIAN_START_URL / CASPIAN_TEST_TABS: used by the tests only */
    const char *start = g_getenv("CASPIAN_START_URL");
    if (!load_tabs() || (start && *start))
        new_tab(start);
    const char *nt = g_getenv("CASPIAN_TEST_TABS");
    for (int k = 1; nt && k < atoi(nt); k++)
        new_tab(start);
    gtk_window_present(GTK_WINDOW(window));
    gtk_widget_grab_focus(entry);
}

int main(int argc, char **argv)
{
    GtkApplication *app = gtk_application_new("org.caspian.browser", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(activate), NULL);
    /* "caspian-browser URL" (links, %u): GApplication would refuse the argument */
    if (argc > 1 && argv[1][0] != '-') {
        char *uri = to_uri(argv[1]);
        if (uri) g_setenv("CASPIAN_START_URL", uri, TRUE);
        g_free(uri);
        argc = 1;
    }
    int rc = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return rc;
}
