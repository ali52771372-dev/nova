#!/usr/bin/env python3
"""
Preview the shell's QML WITHOUT building the C++ part.

    pip install PySide6-Essentials
    python3 tools/qml-preview/preview.py                 # open a window
    python3 tools/qml-preview/preview.py --shots outdir  # write PNG screenshots

The C++ types (ShellSettings, AppLauncher, TileModel, AppListModel) are
replaced by small QML stubs in stubs/ and the app icons are drawn by a tiny
image provider, so you can iterate on the look in seconds. This is a
design/QA aid only - the real binary uses the C++ implementations.
"""
import argparse, os, shutil, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, "..", "..", "src"))

ap = argparse.ArgumentParser()
ap.add_argument("--shots", metavar="DIR", help="write screenshots of several screens and exit")
ap.add_argument("--size", default="480x854")
ap.add_argument("--light", action="store_true", help="start with the light theme")
args = ap.parse_args()

if args.shots:
    os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
    os.environ.setdefault("QT_QUICK_BACKEND", "software")
os.environ["QML_XHR_ALLOW_FILE_READ"] = "1"

from PySide6.QtCore import QObject, QTimer, QUrl, Qt, QMetaObject, QPointF, QRectF, QSize, QPoint
from PySide6.QtGui import (QGuiApplication, QImage, QPainter, QColor, QPen, QBrush,
                           QLinearGradient, QRadialGradient, QPolygonF)
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuick import QQuickImageProvider, QQuickWindow
from PySide6.QtTest import QTest

# ------------------------------------------------------------------ module dir
build = tempfile.mkdtemp(prefix="caspian-preview-")
mod = os.path.join(build, "caspian", "shell")
os.makedirs(mod)
wpdir = os.path.join(build, "wallpapers")
os.makedirs(wpdir)

def make_wallpapers():
    paths = []
    specs = [((10, 30, 70), (120, 190, 255)), ((60, 10, 50), (255, 140, 90)),
             ((5, 50, 40), (160, 230, 150))]
    for n, (c1, c2) in enumerate(specs):
        img = QImage(540, 960, QImage.Format_RGB32)
        p = QPainter(img)
        g = QLinearGradient(0, 0, 0, 960)
        g.setColorAt(0, QColor(*c1)); g.setColorAt(1, QColor(*c2))
        p.fillRect(0, 0, 540, 960, g)
        p.setPen(Qt.NoPen)
        p.setBrush(QColor(255, 255, 255, 40))
        p.drawEllipse(QPointF(380, 260), 200, 200)
        p.setBrush(QColor(0, 0, 0, 50))
        p.drawEllipse(QPointF(120, 760), 260, 260)
        p.end()
        path = os.path.join(wpdir, f"wallpaper{n+1}.png")
        img.save(path)
        paths.append(path)
    return paths

wallpapers = make_wallpapers()

cfgdir = os.path.join(build, "config")
os.makedirs(cfgdir, exist_ok=True)
for ic in ("start-icon.png", "start-icon-dark.png"):
    src_ic = os.path.join(SRC, "qml", "icons", ic)
    if os.path.exists(src_ic):
        shutil.copyfile(src_ic, os.path.join(cfgdir, ic))

stub_names = []
for f in os.listdir(os.path.join(HERE, "stubs")):
    s = open(os.path.join(HERE, "stubs", f)).read()
    s = s.replace("@WALLPAPERS@", repr(wallpapers).replace("'", '"'))
    s = s.replace("/tmp/caspian-preview-settings.json", os.path.join(cfgdir, "settings.json"))
    open(os.path.join(mod, f), "w").write(s)
    stub_names.append(f[:-4])

qml_files = []
for f in sorted(os.listdir(os.path.join(SRC, "qml"))):
    if f in ("Main.qml", "Theme.qml", "Demo.qml") or not f.endswith(".qml"):
        continue
    os.symlink(os.path.join(SRC, "qml", f), os.path.join(mod, f))
    qml_files.append(f[:-4])
os.symlink(os.path.join(SRC, "qml-plain", "Theme.qml"), os.path.join(mod, "Theme.qml"))
os.symlink(os.path.join(SRC, "qml", "icons"), os.path.join(mod, "icons"))

singletons = {"Theme", "ShellSettings", "AppLauncher", "Telephony", "IdleMonitor",
              "InputInjector", "NetworkService", "SystemControl"}
with open(os.path.join(mod, "qmldir"), "w") as q:
    q.write("module caspian.shell\n")
    for n in sorted(set(qml_files + stub_names + ["Theme"])):
        q.write(("singleton " if n in singletons else "") + f"{n} 1.0 {n}.qml\n")

# ------------------------------------------------------------------ icons
class Icons(QQuickImageProvider):
    """Flat white pictograms, like the monochrome Caspian glyphs."""
    def __init__(self):
        super().__init__(QQuickImageProvider.Image)

    def requestImage(self, id, size, requested):
        name = id.split("?")[0]
        S = 256
        img = QImage(S, S, QImage.Format_ARGB32)
        img.fill(Qt.transparent)
        p = QPainter(img)
        p.setRenderHint(QPainter.Antialiasing)
        w = QColor("white")
        pen = QPen(w, 18, Qt.SolidLine, Qt.RoundCap, Qt.RoundJoin)
        p.setPen(pen); p.setBrush(Qt.NoBrush)
        d = {
         "phone":   lambda: (p.save(), p.translate(128,128), p.rotate(-40),
                             p.drawRoundedRect(QRectF(-48,-84,96,168),18,18),
                             p.drawLine(-20,60,20,60), p.restore()),
         "chat":    lambda: (p.drawRoundedRect(QRectF(30,40,196,130),24,24),
                             p.drawPolyline(QPolygonF([QPointF(70,170),QPointF(60,222),QPointF(120,170)]))),
         "person":  lambda: (p.drawEllipse(QPointF(128,88),42,42),
                             p.drawArc(QRectF(44,150,168,150),0,180*16)),
         "mail":    lambda: (p.drawRect(QRectF(28,56,200,144)),
                             p.drawPolyline(QPolygonF([QPointF(28,60),QPointF(128,140),QPointF(228,60)]))),
         "calendar":lambda: (p.drawRect(QRectF(34,52,188,164)), p.drawLine(34,96,222,96),
                             p.drawLine(80,30,80,68), p.drawLine(176,30,176,68),
                             p.setBrush(w), p.drawRect(QRectF(66,120,28,28)), p.drawRect(QRectF(114,120,28,28))),
         "camera":  lambda: (p.drawRoundedRect(QRectF(26,70,204,140),18,18),
                             p.drawEllipse(QPointF(128,140),42,42), p.drawLine(80,70,96,44),p.drawLine(96,44,160,44),p.drawLine(160,44,176,70)),
         "photos":  lambda: (p.drawRect(QRectF(30,44,196,168)), p.drawEllipse(QPointF(180,92),16,16),
                             p.drawPolyline(QPolygonF([QPointF(30,200),QPointF(100,120),QPointF(150,170),QPointF(184,140),QPointF(226,190)]))),
         "clock":   lambda: (p.drawEllipse(QPointF(128,128),92,92), p.drawLine(128,128,128,70), p.drawLine(128,128,172,150)),
         "globe":   lambda: (p.drawEllipse(QPointF(128,128),94,94), p.drawEllipse(QPointF(128,128),42,94),
                             p.drawLine(34,128,222,128), p.drawArc(QRectF(44,58,168,100),0,180*16)),
         "map":     lambda: (p.drawPolygon(QPolygonF([QPointF(36,60),QPointF(100,44),QPointF(156,64),QPointF(220,48),QPointF(220,200),QPointF(156,216),QPointF(100,196),QPointF(36,212)])),
                             p.drawLine(100,44,100,196), p.drawLine(156,64,156,216)),
         "music":   lambda: (p.drawEllipse(QPointF(86,190),30,24), p.drawLine(114,186,114,58), p.drawLine(114,58,196,44),
                             p.drawLine(196,44,196,150), p.drawEllipse(QPointF(168,156),30,24)),
         "bag":     lambda: (p.drawRect(QRectF(44,86,168,128)), p.drawArc(QRectF(88,36,80,100),0,180*16)),
         "gear":    lambda: (p.drawEllipse(QPointF(128,128),58,58), p.drawEllipse(QPointF(128,128),20,20),
                             [ (p.save(), p.translate(128,128), p.rotate(a), p.drawLine(0,-76,0,-100), p.restore()) for a in range(0,360,45) ]),
         "calc":    lambda: (p.drawRoundedRect(QRectF(50,30,156,196),14,14), p.drawRect(QRectF(74,54,108,40)),
                             [p.drawPoint(QPointF(88+i*40, 128+j*40)) for i in range(3) for j in range(3)]),
         "sun":     lambda: (p.drawEllipse(QPointF(128,128),44,44),
                             [ (p.save(), p.translate(128,128), p.rotate(a), p.drawLine(0,-66,0,-96), p.restore()) for a in range(0,360,45) ]),
         "folder":  lambda: (p.drawPolygon(QPolygonF([QPointF(30,64),QPointF(100,64),QPointF(120,88),QPointF(226,88),QPointF(226,210),QPointF(30,210)]))),
         "terminal":lambda: (p.drawRect(QRectF(28,50,200,156)), p.drawPolyline(QPolygonF([QPointF(60,90),QPointF(100,128),QPointF(60,166)])), p.drawLine(116,170,168,170)),
         "game":    lambda: (p.drawRoundedRect(QRectF(26,86,204,100),44,44), p.drawLine(70,136,110,136), p.drawLine(90,116,90,156), p.drawEllipse(QPointF(170,126),10,10), p.drawEllipse(QPointF(192,148),10,10)),
         "mic":     lambda: (p.drawRoundedRect(QRectF(92,28,72,120),36,36), p.drawArc(QRectF(60,80,136,110),180*16,180*16), p.drawLine(128,190,128,226)),
        }
        if name in d:
            d[name]()
        else:
            p.drawRect(QRectF(50, 50, 156, 156))
        p.end()
        return img

# ------------------------------------------------------------------ LiveTiles stub
from PySide6.QtCore import Property, Signal, Slot

class LiveTilesStub(QObject):
    """Stand-in for the C++ LiveTileService context property."""
    dataChanged = Signal()
    def __init__(self):
        super().__init__()
        self._note = ""
        self._cpu = 12
        t = QTimer(self); t.timeout.connect(self._tick); t.start(1500)
    def _tick(self):
        self._cpu = (self._cpu * 7 + 31) % 97
        self.dataChanged.emit()
    cpuPercent = Property(int, lambda s: s._cpu, notify=dataChanged)
    memPercent = Property(int, lambda s: 58, notify=dataChanged)
    memText = Property(str, lambda s: "4.6 / 7.9 GiB", notify=dataChanged)
    diskPercent = Property(int, lambda s: 41, notify=dataChanged)
    diskText = Property(str, lambda s: "112.4 GiB free", notify=dataChanged)
    uptimeText = Property(str, lambda s: "3 h 12 min", notify=dataChanged)
    temperatureText = Property(str, lambda s: "47 °C", notify=dataChanged)
    networkText = Property(str, lambda s: "wlan0", notify=dataChanged)
    batteryAvailable = Property(bool, lambda s: True, notify=dataChanged)
    batteryPercent = Property(int, lambda s: 73, notify=dataChanged)
    timeText = Property(str, lambda s: "12:00", notify=dataChanged)
    dateText = Property(str, lambda s: "Sat, 12 Dec", notify=dataChanged)
    @Slot(str, str, result="QVariantMap")
    def tileInfo(self, appId, name):
        return {}
    @Slot(result=str)
    def loadQuickNote(self): return self._note
    @Slot(str, result=bool)
    def saveQuickNote(self, t): self._note = t; return True

# ------------------------------------------------------------------ run
app = QGuiApplication(sys.argv)
app.setApplicationName("caspian-preview")

# Same bundled faces as the real binary (: /fonts): without them the preview
# falls back to DejaVu and every size looks wrong.
from PySide6.QtGui import QFontDatabase
fontdir = os.path.join(SRC, "qml", "fonts")
loaded = []
for f in sorted(os.listdir(fontdir)):
    if f.lower().endswith((".ttf", ".otf")):
        fid = QFontDatabase.addApplicationFont(os.path.join(fontdir, f))
        if fid >= 0:
            loaded += QFontDatabase.applicationFontFamilies(fid)
print("fonts:", sorted(set(loaded)))
engine = QQmlApplicationEngine()
engine.addImportPath(build)
provider = Icons()
engine.addImageProvider("appicon", provider)
ctx = engine.rootContext()
live_stub = LiveTilesStub()
ctx.setContextProperty("LiveTiles", live_stub)
ctx.setContextProperty("demoSizeStr", args.size)
ctx.setContextProperty("startupSocket", "")
ctx.setContextProperty("startupWallpaper", "")
ctx.setContextProperty("startupNoLock", bool(args.shots))   # shots start unlocked
engine.load(QUrl.fromLocalFile(os.path.join(SRC, "qml", "Demo.qml")))
if not engine.rootObjects():
    sys.exit("QML failed to load (see errors above)")
win = engine.rootObjects()[0]
shell = win.findChild(QObject, "shell")

def call(name, *a):
    QMetaObject.invokeMethod(shell, name, Qt.DirectConnection)

def pump(ms=400):
    QTest.qWait(ms)

if not args.shots:
    sys.exit(app.exec())

outdir = args.shots
os.makedirs(outdir, exist_ok=True)

def shot(name, wait=700):
    pump(wait)
    img = win.grabWindow()
    img.save(os.path.join(outdir, name + ".png"))
    print("saved", name)

def tap(x, y):
    pt = QPoint(int(x), int(y))
    QTest.mouseClick(win, Qt.LeftButton, Qt.NoModifier, pt, 60)
    pump(300)

def drag(x1, y1, x2, y2, steps=8):
    QTest.mousePress(win, Qt.LeftButton, Qt.NoModifier, QPoint(x1, y1))
    for i in range(1, steps + 1):
        QTest.mouseMove(win, QPoint(int(x1 + (x2 - x1) * i / steps), int(y1 + (y2 - y1) * i / steps)))
        pump(20)
    QTest.mouseRelease(win, Qt.LeftButton, Qt.NoModifier, QPoint(x2, y2))
    pump(300)

W, H = win.width(), win.height()
pump(1200)


shot("01-start")

# swipe down from the top edge -> action center (also tests finger tracking)
QMetaObject.invokeMethod(shell, "notify", Qt.DirectConnection,
    __import__("PySide6.QtCore").QtCore.Q_ARG("QVariant", "Messaging"),
    __import__("PySide6.QtCore").QtCore.Q_ARG("QVariant", "Anna"),
    __import__("PySide6.QtCore").QtCore.Q_ARG("QVariant", "Are we still meeting at 6?"))
QMetaObject.invokeMethod(shell, "notify", Qt.DirectConnection,
    __import__("PySide6.QtCore").QtCore.Q_ARG("QVariant", "Calendar"),
    __import__("PySide6.QtCore").QtCore.Q_ARG("QVariant", "Team sync in 15 minutes"),
    __import__("PySide6.QtCore").QtCore.Q_ARG("QVariant", "Room 4 - video call"))
drag(W // 2, 8, W // 2, int(H * 0.55))
shot("02-action-center")
call("expandActionCenter")
shot("03-action-center-expanded")
call("closeActionCenter"); pump(500)

call("showApps"); shot("04-apps")
call("showJumpList"); shot("05-jumplist")
# tap the "M" cell (4 columns; # A B C / D E F G / H I J K / L M ...)
QTest.mouseClick(win, Qt.LeftButton, Qt.NoModifier, QPoint(int(W * 0.375), int(H * 0.57)), 60)
shot("06-after-jump")

# light theme through the real settings page
call("openSettings"); pump(300)
tap(W * 0.75, 210); shot("07-settings-light")
tap(W * 0.5, 330)                                   # a different accent
tap(W * 0.9, 395)                                   # magenta-ish swatch
shot("08-settings-accent")
tap(W * 0.25, 210)                                  # back to dark
# wallpaper picker + Start with wallpaper
call("showWallpaperPicker"); shot("09-wallpaper-picker")
tap(W * 0.45, 205)                                  # second image (gradient)
tap(W - 50, 45)                                     # Done
tap(W // 2, int(H * 0.97))                          # Start button: closes settings
shot("10-start-wallpaper")

# press-and-tilt: press a tile, look, slide off, release
QTest.mousePress(win, Qt.LeftButton, Qt.NoModifier, QPoint(int(W * 0.22), int(H * 0.12)))
pump(120); shot("11-tile-pressed", 10)
QTest.mouseMove(win, QPoint(int(W * 0.22), int(H * 0.60))); pump(100)
QTest.mouseRelease(win, Qt.LeftButton, Qt.NoModifier, QPoint(int(W * 0.22), int(H * 0.60)))
pump(300)
# edit mode via long press
QTest.mousePress(win, Qt.LeftButton, Qt.NoModifier, QPoint(int(W * 0.7), int(H * 0.45)))
pump(600); QTest.mouseRelease(win, Qt.LeftButton, Qt.NoModifier, QPoint(int(W * 0.7), int(H * 0.45)))
shot("12-edit-mode")
tap(W // 2, int(H * 0.97) - 140)                    # Back button area
# lock screen + swipe up to unlock
call("lock"); shot("13-lock")
drag(W // 2, int(H * 0.8), W // 2, int(H * 0.25), 10)
shot("14-after-unlock")
print("done")

# ---- status bar with fake battery + Wi-Fi data
fake = os.path.join(build, "fake"); os.makedirs(fake + "/BAT0")
open(fake + "/BAT0/capacity", "w").write("73\n")
open(fake + "/BAT0/status", "w").write("Charging\n")
open(fake + "/wireless", "w").write(
 "Inter-| sta-|   Quality        |   Discarded packets\n"
 " face | tus | link level noise |  nwid\n"
 " wlan0: 0000   52.  -58.  -256        0\n")
open(os.path.join(build, "TopBarTest.qml"), "w").write(
 'import QtQuick\nimport caspian.shell\nWindow { width: 480; height: 80; visible: true; color: "black"\n'
 ' TopBar { anchors.left: parent.left; anchors.right: parent.right;'
 ' powerSupplyDir: "%s"; wirelessFile: "%s/wireless" } }\n' % (fake, fake))
engine.load(QUrl.fromLocalFile(os.path.join(build, "TopBarTest.qml")))
w2 = engine.rootObjects()[-1]
QTest.qWait(1200)
w2.grabWindow().save(os.path.join(outdir, "15-statusbar.png"))
print("saved statusbar")
