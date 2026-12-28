# caspian-browser: مرورگر سبک با موتور litehtml

این بسته مرحله ۱ و بخش‌هایی از مرحله ۲ را شامل می‌شود. مرورگر بدون Qt WebEngine، بدون GTK و بدون WebKit است.

## ساختار

- `engine/`: موتور بدون Qt. litehtml (BSD-3، commit ثابت `13a32c7`) برای HTML و CSS، FreeType برای فونت، HarfBuzz برای shaping و اندازه‌گیری متن. خروجی یک فهرست رسم JSON است.
  - `tools/caspian-render`: اجرای موتور روی یک فایل HTML و چاپ فهرست رسم.
  - `tools/preview_dl.py`: رسم فهرست رسم به PNG برای بررسی بدون Qt.
- `app/`: برنامه Qt Quick (Qt 6.4). دانلود، تاریخچه، نوار آدرس و رابط. `Main.qml` بدون QtQuick.Controls است.
  - `tests/`: تست‌های ناوبری با صفحات محلی.

## ساخت

پیش‌نیازها (Ubuntu 24.04 یا Alpine با نسخه‌های مشابه):

    sudo apt install cmake g++ pkg-config libfreetype-dev libharfbuzz-dev \
        qt6-base-dev qt6-declarative-dev qml6-module-qtquick qml6-module-qtquick-controls \
        qml6-module-qtquick-layouts qml6-module-qtquick-window qml6-module-qtqml-workerscript \
        qml6-module-qtqml-models

ساخت:

    cd app && cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4

اجرا (فونت را خودتان مشخص کنید):

    export CASPIAN_BROWSER_FONT=/path/Selawik-Regular.ttf
    export CASPIAN_BROWSER_FONT_BOLD=/path/Selawik-Bold.ttf
    ./build/caspian-browser https://example.com

تست‌ها:

    CASPIAN_TEST_FONT=/path/Selawik-Regular.ttf CASPIAN_TEST_PAGES=$PWD/tests/pages \
        ./build/test_browser
    ./engine/build/test_engine /path/Selawik-Regular.ttf

## وضعیت

بررسی‌شده روی x86-64 با Qt 6.4.2:

- ساخت موتور و برنامه بدون هشدار.
- کامپایل `engine.cpp` و `caspian-render.cpp` برای aarch64 (بدون لینک، چون کتابخانه‌های ARM64 نصب نبودند).
- تست‌های موتور: URL، رنگ‌ها، لینک، لیست، تصویر، reflow.
- تست‌های برنامه (۶ مورد): بارگذاری، کلیک روی لینک، عقب و جلو، کلیک در فضای خالی، scheme نامعتبر.
- عکس واقعی از رابط در حالت offscreen (`screenshot-sample-page.png`).

بررسی‌نشده:

- اجرا روی Raspberry Pi (کامپایل و لینک aarch64 با کتابخانه‌های ARM64).
- جایگزینی `webkit-browser` در CMake و APKBUILD پوسته. این کار انجام نشده است.
- HTTPS واقعی روی شبکه (تست‌ها فایل محلی استفاده کردند).

## محدودیت‌ها

- دانلود CSS خارجی همگام است و در آن لحظه رابط منتظر می‌ماند.
- اندازه تصاویر بدون `width`/`height` صفر است.
- چک‌باکس، رادیو و سلکت رسم نمی‌شوند.
- گرادیان و حاشیه نقطه‌چین رسم نمی‌شوند.
- لینک‌های داخلی `#anchor` اسکرول نمی‌کنند.
- کدگذاری غیر UTF-8 تبدیل نمی‌شود.
- JavaScript اجرا نمی‌شود (مرحله ۳ هنوز انجام نشده است).

## مرحله ۳ (کار بعدی)

QuickJS (MIT) برای JavaScript و یک لایه DOM محدود. این بخش بزرگ‌ترین کار باقی‌مانده است.
