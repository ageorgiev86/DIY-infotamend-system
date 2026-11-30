import QtQuick

// Base for every screen. Main.qml shows the title and hints, and passes the
// keys it does not handle globally to handleKey(). Return true when the key
// was used; ESC that is not used takes the user back to the home screen.
Item {
    property string title
    property var hints: []

    function handleKey(key, isLong) { return false }
}
