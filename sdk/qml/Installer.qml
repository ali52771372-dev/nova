import QtQuick
import Caspian

CaspianApp {
    id: app
    heading: "نصب برنامه"
    property string state_: "ask"      // ask | busy | done | failed
    property string message: Setup.error
    readonly property string signature: Setup.info.signature || "none"
    readonly property string publisher: Setup.info.publisher || ""
    readonly property var names: ({
        "files": "خواندن و تغییر فایل‌های شما",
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
            visible: !Setup.error
            font.pixelSize: app.u * 0.75
            color: app.signature === "trusted" ? "#2fa866"
                 : app.signature === "invalid" ? "#ff6b6b" : "#e0a000"
            text: app.signature === "trusted" ? "امضا شده توسط «" + app.publisher + "» و مورد اعتماد شماست."
                : app.signature === "unknown" ? "امضا شده توسط «" + app.publisher + "» که در فهرست ناشران مورد اعتماد شما نیست."
                : app.signature === "invalid" ? "امضا معتبر نیست؛ بسته تغییر کرده یا جعلی است و نصب نمی‌شود."
                : "این بسته امضا ندارد. فقط اگر به سازنده‌اش اعتماد دارید نصب کنید."
        }
        Label {
            width: parent.width
            visible: !Setup.error && app.state_ === "ask" && app.signature !== "invalid"
            text: "فقط برنامه‌هایی را نصب کنید که به سازنده‌شان اعتماد دارید."
            color: "#808080"
            font.pixelSize: app.u * 0.7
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
            visible: !Setup.error && app.state_ === "ask" && app.signature !== "invalid"
            text: "نصب"
            onClicked: { app.state_ = "busy"; Setup.install(app.signature !== "trusted") }
        }
        Button {
            width: parent.width
            visible: app.state_ !== "busy"
            text: app.state_ === "ask" && !Setup.error && app.signature !== "invalid" ? "انصراف" : "بستن"
            onClicked: Qt.quit()
        }
    }
}
