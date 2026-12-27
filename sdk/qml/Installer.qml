import QtQuick
import Caspian

CaspianApp {
    id: app
    heading: "نصب برنامه"
    property string state_: "ask"      // ask | busy | done | failed
    property string message: Setup.error
    readonly property var names: ({
        "files": "خواندن و تغییر همه‌ی فایل‌های شما",
        "network": "استفاده از اینترنت",
        "notifications": "نمایش اعلان",
        "backend": "اجرای کد Python/C++ با دسترسی کامل کاربر شما"
    })

    Connections {
        target: Setup
        function onFinished(ok, msg) {
            app.message = msg
            app.state_ = ok ? "done" : "failed"
        }
    }
    Column {
        width: parent.width
        spacing: app.u * 0.7
        Label {
            width: parent.width
            font.pixelSize: app.u * 1.3
            text: Setup.error ? "این بسته قابل نصب نیست"
                                  : (Setup.info.name + "  " + Setup.info.version)
        }
        Label {
            width: parent.width
            visible: !Setup.error
            text: {
                const p = Setup.info.permissions || []
                return p.length ? "دسترسی‌ها:\n" + p.map(x => "• " + (app.names[x] || x)).join("\n")
                                : "این برنامه دسترسی ویژه‌ای نمی‌خواهد."
            }
        }
        Label {
            width: parent.width
            visible: !Setup.error && app.state_ === "ask"
            color: "#e0a000"
            text: "فقط برنامه‌هایی را نصب کنید که به سازنده‌شان اعتماد دارید."
        }
        Label {
            width: parent.width
            text: app.state_ === "busy" ? "در حال نصب…"
                : app.state_ === "done" ? "نصب شد. آیکن آن در فهرست برنامه‌هاست."
                : app.message
        }
        Button {
            width: parent.width
            primary: true
            visible: !Setup.error && app.state_ === "ask"
            text: "نصب"
            onClicked: { app.state_ = "busy"; Setup.install() }
        }
        Button {
            width: parent.width
            visible: app.state_ !== "busy"
            text: app.state_ === "ask" && !Setup.error ? "انصراف" : "بستن"
            onClicked: Qt.quit()
        }
    }
}
