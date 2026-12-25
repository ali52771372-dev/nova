// PREVIEW STUB of the C++ singleton of the same name.
pragma Singleton
import QtQuick

QtObject {
    property bool enabled: true
    property int screenOffAfter: 60
    property int lockDelay: 0
    readonly property bool screenOff: false
    signal lockDue()
    signal woke()
    function poke() {}
    function wake() {}
    function screenOffNow() {}
}
