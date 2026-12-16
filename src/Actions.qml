import QtQuick
// OWNER: commands agent. Stub; see docs/architecture.md.
Item {
    function run(id) {
        if (id === "volume-up") player.volume = player.volume + 5
        else if (id === "volume-down") player.volume = player.volume - 5
    }
    Shortcut { sequence: "Space"; onActivated: player.togglePause() }
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }
}
