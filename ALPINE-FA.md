# Caspian روی آلپاین (رزبری پای ۶۴ بیتی)

## ۱) ساخت بسته (یکی از سه راه)
**الف) GitHub Actions (پیشنهادی):** پروژه را در یک مخزن GitHub بگذارید (پوشه‌ی `.github` هم باشد). تب Actions، کار `alpine-apk`، و بعد از پایان، فایل `caspian-apk-aarch64` را دانلود کنید.

**ب) کامپیوتر خودتان با Docker** (در ریشه‌ی پروژه؛ روی x86 شبیه‌سازی می‌شود و کندتر است):

    docker run --privileged --rm tonistiigi/binfmt --install arm64
    docker run --rm --platform linux/arm64 -v "$PWD:/src" alpine:3.25 sh /src/packaging/alpine/build-apk.sh

**ج) روی خود پای** (مخزن community باید فعال باشد؛ با کاربر root):

    sh packaging/alpine/build-apk.sh

خروجی در `packaging/alpine/out/` است.

## ۲) نصب روی پای
فایل `.apk` اصلی (`caspian-shell-2.0.0-r1.apk`) و `setup-pi.sh` را روی پای کپی کنید:

    sh setup-pi.sh نام_کاربر caspian-shell-2.0.0-r1.apk
    reboot

بعد با همان کاربر در کنسول وارد شوید و `caspian-start` را اجرا کنید.
نسخه‌ی آلپاینِ پای باید با نسخه‌ی ساخت (۳٫۲۵) یکی باشد.

## اگر صدا یا فیلم پخش نشد
داخل ترمینال Caspian اجرا کنید: `caspian-media-check`
- فیلم فقط با `eglfs` و GPU کار می‌کند؛ با `CASPIAN_PLATFORM=linuxfb` منتظر تصویر ویدیو نباشید.
- خروجی صدا: هنگام ورود، HDMI خودکار انتخاب می‌شود. تغییر دستی: `caspian-audio-output hdmi` یا `caspian-audio-output jack`. برای جک دائمی، `export CASPIAN_AUDIO_OUTPUT=jack` را در `~/.profile` بگذارید.
- در نصب diskless برای ماندن تغییرات `lbu commit` بزنید.
