# برنامه‌نویسی برای Caspian (نسخه‌ی ۱)

ظاهر برنامه با **QML** و منطق آن با **JavaScript** نوشته می‌شود. اگر لازم شد،
یک بک‌اند **Python** یا **C++** هم اضافه می‌کنید. هر برنامه در یک فایل `.capp` نصب می‌شود.

## ۱. شروع (روی خود رزبری، در Terminal)

```sh
caspian new myapp          # پروژه‌ی آماده
caspian run myapp          # اجرا؛ با هر ذخیره‌ی فایل دوباره بارگذاری می‌شود
caspian pack myapp         # ساخت myapp-1.0.capp
caspian install myapp-1.0.capp   # برای بسته‌ی امضانشده از شما تأیید می‌گیرد
```

نام پوشه فقط از حروف انگلیسی کوچک، عدد، `.`، `_` و `-` باشد.
`caspian new x --python` و `caspian new x --cpp` نمونه‌ی دارای بک‌اند می‌سازند.

## ۲. ساختار پروژه

```
myapp/
├── app.json          نام، نسخه، آیکن، مجوزها
├── icon.png
├── ui/main.qml       ظاهر و منطق (اجباری)
├── backend/main.py   بک‌اند Python (اختیاری)
├── backend/lib/      کتابخانه‌های Python برنامه (اختیاری)
├── native/           کد C++ (اختیاری)
└── bin/aarch64/backend   خروجی کامپایل‌شده‌ی C++
```

```json
{ "id": "myapp", "name": "برنامه‌ی من", "version": "1.0",
  "rtl": true, "permissions": [] }
```

`"rtl": true` چیدمان را راست‌به‌چپ می‌کند.

## ۳. اولین برنامه

```qml
import QtQuick
import Caspian

CaspianApp {
    id: app
    property int count: Storage.load("count", 0)

    function add() {
        count += 1
        Storage.save("count", count)
    }

    Column {
        anchors.centerIn: parent
        spacing: app.u            // u واحد اندازه است و با صفحه تغییر می‌کند
        Label  { text: app.count }
        Button { text: "اضافه کن"; primary: true; onClicked: app.add() }
    }
}
```

## ۴. قطعه‌های آماده

| قطعه | کار | ویژگی‌ها و رویدادها |
|---|---|---|
| `CaspianApp` | پنجره‌ی برنامه | `heading`، `u`، `push(component)`، `pop()`، `backHandler` |
| `Label` | متن | `text` |
| `Button` | دکمه | `text`، `primary`، `onClicked` |
| `TextField` | ورودی متن | `text`، `placeholder`، `password`، `onAccepted`، `clear()` |
| `ItemList` | فهرست | `model`، `onTapped(i)`، `onHeld(i)` |
| `Toggle` | کلید روشن/خاموش | `checked`، `text`، `onToggled` |

همه‌ی امکانات QtQuick (انیمیشن، تصویر، `Canvas`، لمس) و `import QtMultimedia` (صدا) هم قابل استفاده‌اند.

**صفحه‌ی دوم:**

```qml
Component { id: second; Label { text: "صفحه‌ی دوم" } }
Button { text: "بعدی"; onClicked: app.push(second) }
```

دکمه‌ی بازگشت پوسته خودش صفحه را می‌بندد و در صفحه‌ی اول به Start می‌رود.

## ۵. امکانات سیستم

| دستور | مجوز لازم |
|---|---|
| `Storage.save(k, v)`، `Storage.load(k, پیش‌فرض)`، `Storage.remove(k)` | — |
| `Files.read(path)`، `Files.write(path, text)`، `Files.list(path)`، `Files.exists`، `Files.remove` | برای پوشه‌ی خود برنامه — ؛ بقیه‌ی فایل‌ها `files` |
| `XMLHttpRequest` (اینترنت) | `network` |
| `Notify.show(عنوان, متن)` | `notifications` |
| `Backend.call(...)` | `backend` |

`Files.home` پوشه‌ی کاربر است. مسیر نسبی (مثل `"a.txt"`) داخل پوشه‌ی خود برنامه است.

## ۶. بک‌اند Python

`backend/main.py`:

```python
from caspian import backend

@backend.method
def add(a, b):
    return a + b

backend.run()
```

در QML (با مجوز `backend`):

```qml
Backend.call("add", [2, 3], (result, error) => label.text = error || result)
```

بک‌اند می‌تواند رویداد هم بفرستد: `backend.emit("progress", 50)` و در QML:

```qml
Connections {
    target: Backend
    function onEvent(name, data) { console.log(name, data) }
}
```

## ۷. بک‌اند C++

کد در `native/backend.cpp` است (نمونه: `caspian new x --cpp`).

```sh
doas apk add g++ pkgconf qt6-qtbase-dev   # یک بار، با اینترنت
caspian build-native myapp
```

کامپایل برای همان دستگاهی است که دستور روی آن اجرا می‌شود. برای نصب روی Pi،
آن را روی خود Pi (یا یک محیط آلپاین aarch64) کامپایل کنید.

## ۸. نصب و حذف

- **نصب:** در برنامه‌ی Files فایل `.capp` را لمس کنید، مجوزها را ببینید و «نصب» را بزنید.
- **حذف:** در فهرست برنامه‌ها آیکن را نگه دارید، `Uninstall` را دو بار بزنید. داده‌ی برنامه هم پاک می‌شود.
- **به‌روزرسانی:** بسته‌ی جدید با همان `id` را نصب کنید. داده‌ها می‌مانند.

## ۹. محدودیت‌های نسخه‌ی ۱ (مهم)

- مجوزها **جداسازی امنیتی کامل نیستند**. بک‌اند Python/C++ همه‌ی دسترسی‌های کاربر شما را دارد.
  فقط برنامه‌ی سازنده‌ی مورد اعتماد را نصب کنید.
- بسته‌ها امضا نمی‌شوند.
- برای برنامه‌ی بانکی یا هر چیز حساس هنوز آماده نیست.

## ۱۰. نوشتن روی Linux Mint

```sh
sudo apt install cmake g++ qt6-base-dev qt6-declarative-dev \
  qml6-module-qtquick qml6-module-qtquick-window qml6-module-qtqml-workerscript
cmake -S sdk -B build-sdk && cmake --build build-sdk && sudo cmake --install build-sdk
```

بعد همان دستورهای `caspian new` و `caspian run` کار می‌کنند.

نمونه‌ها: `/usr/share/caspian/sdk/examples` (hello، todo، paddle، cpu-temp، cpp-backend)

## ۱۱. نسخه‌ی API (`apiLevel`)

هر برنامه در `app.json` شماره‌ی نسخه‌ی API که به آن نیاز دارد را می‌گوید:

```json
{ "id": "myapp", "apiLevel": 1, ... }
```

این نسخه ۱ است. اگر برنامه‌ای `apiLevel` بالاتر از سیستم شما بخواهد، نصب نمی‌شود و
پیام می‌دهد که پوسته را به‌روز کنید. نسخه‌ی API فقط وقتی بالا می‌رود که برنامه‌های
قبلی ممکن است خراب شوند.

## ۱۲. پایگاه داده (`Db`)

برای داده‌ی بیشتر از چند کلید، از SQLite استفاده کنید. هر برنامه پایگاه داده‌ی
خودش را دارد و به هیچ مجوزی نیاز ندارد.

```qml
Db.run("CREATE TABLE IF NOT EXISTS notes (id INTEGER PRIMARY KEY, text TEXT)")
Db.run("INSERT INTO notes (text) VALUES (?)", ["خرید نان"])
const rows = Db.query("SELECT id, text FROM notes WHERE text LIKE ?", ["%نان%"])
```

- `Db.query(sql, [پارامترها])` ردیف‌ها را به‌صورت آرایه‌ای از شیء برمی‌گرداند.
- `Db.run(sql, [پارامترها])` تعداد ردیف‌های تغییرکرده را برمی‌گرداند.
- `Db.lastId()` شناسه‌ی آخرین ردیف درج‌شده است.
- همیشه پارامترها را با `?` بفرستید، نه با چسباندن متن به SQL.
- فراخوانی‌ها همزمان‌اند، پس کوتاه نگهشان دارید (چند میلی‌ثانیه). کار طولانی را به بک‌اند بدهید.

نمونه: `examples/db-demo`.

## ۱۳. درخواست HTTP (`Http`)

به مجوز `network` نیاز دارد. خطاها یک شیء استاندارد هستند، نه استثنا:

```qml
Http.getJson("https://example.com/api/products", (data, error) => {
    if (error) {
        // error.code: "offline" | "http" | "parse"
        // error.status و error.message هم هست
        status.text = error.message
        return
    }
    list.model = data
})

Http.postJson("https://example.com/api/orders", { items: cart }, (data, error) => { })
```

- اگر سرور جواب نداد، یک بار دوباره امتحان می‌کند (`Http.retries`).
- زمان انتظار را با `Http.timeout` (میلی‌ثانیه) تنظیم کنید.
- پاسخ‌ها خودکار JSON می‌شوند. اگر JSON نبود، خطای `parse` می‌گیرید.

## ۱۴. امضای بسته

امضا نشان می‌دهد بسته را چه کسی ساخته و بعد از امضا تغییر نکرده است.

```sh
caspian keygen ali              # یک بار: کلید خصوصی شما را می‌سازد
caspian pack myapp --key ali    # بسته‌ی امضاشده
```

بسته‌ای که امضا نداشته باشد یا ناشرش ناشناخته باشد، با `caspian install` از شما
تأیید می‌گیرد. در اسکریپت (بدون ترمینال تعاملی) فقط با `--allow-unsigned` نصب می‌شود.

کلید خصوصی (`~/.config/caspian/keys/ali.pem`) را **هرگز** به کسی ندهید و جای امن
نگه دارید. کلید عمومی (`ali.pub.pem`) را برای کاربرانتان بفرستید. آن‌ها با یک دستور
به ناشر مورد اعتماد اضافه می‌کنند:

```sh
caspian trust ali ali.pub.pem
```

وضعیت امضا در صفحه‌ی نصب دیده می‌شود:

| وضعیت | معنی | نصب |
|---|---|---|
| **trusted** | امضای ناشر مورد اعتماد شما درست است | بله |
| **unknown** | امضا درست به نظر می‌رسد، ولی ناشر را نمی‌شناسید | فقط با تأیید شما |
| **none** | امضا ندارد | فقط با تأیید شما |
| **invalid** | امضا خراب است یا فایلی بعد از امضا تغییر کرده | خیر |

## ۱۵. بررسی برنامه و سیستم

```sh
caspian check myapp              # خطاهای رایج را پیدا می‌کند
caspian check myapp-1.0.capp
caspian doctor                   # آماده بودن سیستم را نشان می‌دهد
caspian --version
```

`check` مجوزهایی را که کد استفاده می‌کند ولی در `app.json` نیست گزارش می‌کند، و خطای
کد Python را هم پیش از نصب پیدا می‌کند. اگر `qmllint` نصب باشد، QML را هم بررسی
می‌کند.

## ۱۶. صدا، دسته‌ی بازی و حلقه‌ی بازی

### حلقه‌ی بازی: `GameLoop`
```qml
import Caspian
GameLoop {
    anchors.fill: parent
    onTick: function (dt) {
        if (goLeft) ball.x -= 200 * dt
        if (action) shoot()
    }
}
```
- `tick(dt)` با نرخ ثابت (پیش‌فرض ۶۰ بار در ثانیه) اجرا می‌شود. سرعت بازی به سرعت نمایش صفحه وابسته نیست.
- ورودی: کلیدهای جهت‌دار و Space/Enter، یا دسته‌ی بازی (پد جهت‌دار، استیک چپ، دکمه‌ی ۰ برای `action`، دکمه‌های ۱ تا ۳ با `button1` تا `button3`).
- خواص: `goLeft`، `goRight`، `goUp`، `goDown`، `action`، `button1`، `button2`، `button3`.
- `running` را false کنید تا حلقه متوقف شود (مثلاً در منوی توقف).

### دسته‌ی بازی: `Gamepad`
- `Gamepad.connected` را بخوانید. سیگنال‌های `button(number, pressed)` و `axis(number, value)` از دستگاه‌های `/dev/input/js*` هستند.
- اگر دسته وصل نباشد، هیچ خطایی نمی‌آید. هر دو ثانیه دوباره بررسی می‌شود تا دسته‌ی تازه وصل‌شده را پیدا کند.

### صدا: `Audio`
```js
Audio.playSound("sounds/hit.wav", 0.8)     // افکت کوتاه، فقط WAV
Audio.playMusic("sounds/theme.ogg", true, 0.3)  // موسیقی، هر فرمت که Qt پشتیبانی کند
Audio.stopMusic()
Audio.stopAll()
Audio.available                           // false یعنی Qt Multimedia نصب نیست
```
- مسیر فایل‌ها باید نسبی باشد و داخل پوشه‌ی برنامه بماند. مسیرهای `..` و فایل‌های بیرون برنامه رد می‌شوند.
- اگر دستگاه صدا نباشد، فراخوانی‌ها `false` برمی‌گردانند و برنامه بدون خطا ادامه می‌دهد.

## ۱۷. جداسازی بک‌اند (sandbox)
بک‌اندهای Python و C++ با `bwrap` (bubblewrap) در فضای جدا اجرا می‌شوند:
- فایل‌های سیستم فقط خواندنی هستند.
- پوشه‌ی برنامه فقط خواندنی است و پوشه‌ی داده‌ی برنامه قابل نوشتن است.
- بدون مجوز `files`، پوشه‌ی خانه دیده نمی‌شود. با `files` پوشه‌ی خانه و `/media` قابل دسترسی‌اند.
- بدون مجوز `network`، بک‌اند شبکه‌ی جدا و خالی دارد. با `network` شبکه‌ی سیستم در دسترس است.
- فرآیندهای دیگر سیستم را نمی‌بیند.

اگر `bwrap` نصب نباشد یا فضای کاربر فعال نباشد، بک‌اند بدون sandbox اجرا می‌شود و `Backend.sandboxed` مقدار `false` می‌دهد. برای نصب: `doas apk add bubblewrap`. `caspian doctor` وضعیت آن را نشان می‌دهد.

**توجه:** sandbox فقط بک‌اند را جدا می‌کند. کد QML و JavaScript برنامه همچنان داخل پوسته اجرا می‌شود و APIهای آن با مجوزها (`Files`، `Notify`، `Http`) کنترل می‌شوند.

## ۱۸. سه‌بعدی: کامپوننت Scene3D

```qml
Scene3D {
    anchors.fill: parent
    quality: "low"                     // "low" برای Pi 3، "high" برای گوشی
    cameraPos: Qt.vector3d(0, 180, car.z + 420)
    cameraLookAt: Qt.vector3d(0, 0, car.z)
    models: [
        { id: "road", x: 0, y: -10, z: -800, sx: 220, sy: 5, sz: 4000, color: "#444950" }
    ]
}
```

- اندازه‌ها (`sx`, `sy`, `sz`) به واحد جهان هستند؛ یک جعبه‌ی ۱۰۰ واحدی همان یک مکعب است.
- `boxHit(a, b)` برای برخورد جعبه‌ای (AABB) است.
- برای سه‌بعدی به بسته‌ی `qt6-qtquick3d` نیاز است. اگر نباشد، پیام کوتاهی نشان داده می‌شود و بقیه‌ی برنامه کار می‌کند.
- نمونه: `sdk/examples/racer3d` (مسابقه‌ی ماشین با فلش چپ و راست).
