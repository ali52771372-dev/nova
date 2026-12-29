// Jumper: a platform game with three levels.
// Move with the arrows or the stick, jump with Space or the gamepad's button 0.
// Jump on enemies to defeat them. Collect coins. Reach the flag to finish.
//
// Speed: the level is drawn with a few merged rectangles, and nothing animates
// on its own. Each tick only moves the player, the enemies and the camera.
import QtQuick
import Caspian

CaspianApp {
    id: app
    title: "پرش"

    // ---- level data: P start, E enemy, S spike, C coin, G flag, # solid ----
    readonly property var levels: [["................................................", "................................................", "................................................", "................................................", "................................................", "......................C..........C..............", "................................................", "....C................C..........C...............", "...###..............###........###..............", "P...............E.........S.E...........S..G....", "##########...######...##########################", "##########...######...##########################"], ["................................................", "................................................", "................................................", "................................................", "................................................", "......CC................CC.........CC...........", "................................................", "................................................", ".....###.....###.......###........###...........", "P...S.......E.........S....E.....S.....E....G...", "#######...######....########...#################", "#######...######....########...#################"], ["................................................", "................................................", "................................................", "................................................", "....................CC..........................", "................................................", "..................####..........................", "....CC........................CCC........CCC....", "..###......###...............###........###.....", "P.......S...E........E...S........E..S.......G..", "######...#####....######...#########...#########", "######...#####....######...#########...#########"]]

    property int levelIndex: 0
    property int lives: 3
    property int coins: 0
    property int levelCoins: 0
    property bool won: false
    property bool paused: false
    property string banner: ""
    property int frame: 0               // bumped every tick so bindings refresh
    property real camX: 0                // in tiles
    property bool tLeft: false          // touch buttons
    property bool tRight: false
    property bool tJump: false

    readonly property real tile: Math.max(6, field.height / 12)   // one tile, in pixels
    property int cols: 0
    property int rows: 12
    property var grid: []
    property var solidRuns: []
    property var spikes: []
    property var coinList: []
    property var enemyList: []
    property var goal: ({ c: 0, r: 0 })

    // physics values, in tiles and seconds
    readonly property real gravity: 30
    readonly property real maxFall: 22
    readonly property real runSpeed: 7
    readonly property real jumpSpeed: -12.5
    readonly property real pw: 0.8
    readonly property real ph: 0.9
    readonly property real enemySpeed: 2.2
    readonly property real enemyH: 0.8

    property var pl: ({ x: 0, y: 0, vx: 0, vy: 0, ground: false, jumpWas: false })

    // ---- helpers ---------------------------------------------------------
    function cell(c, r) {
        if (r < 0 || r >= app.rows) return "."       // above or below the level: empty
        if (c < 0 || c >= app.cols) return "#"       // the level edges are walls
        return app.grid[r].charAt(c)
    }
    function solid(c, r) { return cell(c, r) === "#" }

    function loadLevel(i) {
        const raw = app.levels[i]
        let w = 0
        for (let k = 0; k < raw.length; ++k) w = Math.max(w, raw[k].length)
        const g = raw.map(function (s) { return s + ".".repeat(w - s.length) })
        app.grid = g
        app.cols = w
        app.rows = g.length

        // merge neighbouring solid tiles into long bars: fewer rectangles to draw
        const runs = []
        const coins = []
        const enemies = []
        const spikes = []
        let start = { c: 1, r: 1 }
        for (let r = 0; r < g.length; ++r) {
            let c = 0
            while (c < w) {
                const ch = g[r].charAt(c)
                if (ch === "#") {
                    let e = c
                    while (e < w && g[r].charAt(e) === "#") e++
                    runs.push({ c: c, r: r, w: e - c })
                    c = e
                    continue
                }
                if (ch === "C") coins.push({ c: c, r: r, alive: true })
                else if (ch === "E") enemies.push({ x: c, y: r + 1 - app.enemyH, dir: 1, alive: true })
                else if (ch === "S") spikes.push({ c: c, r: r })
                else if (ch === "P") start = { c: c, r: r }
                else if (ch === "G") app.goal = { c: c, r: r }
                c++
            }
        }
        app.solidRuns = runs
        app.coinList = coins
        app.enemyList = enemies
        app.spikes = spikes
        app.levelCoins = 0
        app.pl = { x: start.c, y: start.r + 1 - app.ph, vx: 0, vy: 0, ground: false, jumpWas: true }
        app.camX = 0
        app.frame++
    }

    function anySolidInCol(c, r0, r1) {
        for (let r = r0; r <= r1; ++r) if (solid(c, r)) return true
        return false
    }
    function anySolidInRow(r, c0, c1) {
        for (let c = c0; c <= c1; ++c) if (solid(c, r)) return true
        return false
    }

    function die() {
        Audio.playSound("sounds/hurt.wav", 0.7)
        app.coins -= app.levelCoins
        app.lives -= 1
        if (app.lives <= 0) {
            app.lives = 3
            app.coins = 0
            app.levelIndex = 0
            app.won = false
            showBanner("از اول شروع کن")
            app.loadLevel(0)
        } else {
            app.loadLevel(app.levelIndex)
        }
        app.pl.jumpWas = true
    }

    function nextLevel() {
        Audio.playSound("sounds/win.wav", 0.8)
        if (app.levelIndex + 1 >= app.levels.length) {
            app.won = true
            showBanner("برنده شدی! دکمه‌ی پرش را بزن")
            return
        }
        app.levelIndex += 1
        showBanner("مرحله " + (app.levelIndex + 1))
        app.loadLevel(app.levelIndex)
    }

    function showBanner(text) {
        app.banner = text
        app.paused = true
        bannerTimer.restart()
    }

    Timer {
        id: bannerTimer
        interval: 1400
        onTriggered: { app.banner = ""; app.paused = false }
    }

    // ---- physics, one fixed step ---------------------------------------
    function step(dt, left, right, jump) {
        const p = app.pl
        p.vx = ((right ? 1 : 0) - (left ? 1 : 0)) * app.runSpeed

        // jump on the press, not while the button is held down
        if (jump && !p.jumpWas && p.ground) {
            p.vy = app.jumpSpeed
            p.ground = false
            Audio.playSound("sounds/jump.wav", 0.6)
        }
        p.jumpWas = jump

        // horizontal move, then stop at walls
        p.x += p.vx * dt
        const r0 = Math.floor(p.y)
        const r1 = Math.floor(p.y + app.ph - 0.001)
        if (p.vx > 0) {
            const c = Math.floor(p.x + app.pw)
            if (anySolidInCol(c, r0, r1)) p.x = c - app.pw - 0.001
        } else if (p.vx < 0) {
            const c = Math.floor(p.x)
            if (anySolidInCol(c, r0, r1)) p.x = c + 1 + 0.001
        }

        // vertical move, then land or hit the ceiling
        p.vy = Math.min(p.vy + app.gravity * dt, app.maxFall)
        p.y += p.vy * dt
        p.ground = false
        const c0 = Math.floor(p.x)
        const c1 = Math.floor(p.x + app.pw - 0.001)
        if (p.vy > 0) {
            const r = Math.floor(p.y + app.ph)
            if (anySolidInRow(r, c0, c1)) {
                p.y = r - app.ph - 0.001
                p.vy = 0
                p.ground = true
            }
        } else if (p.vy < 0) {
            const r = Math.floor(p.y)
            if (anySolidInRow(r, c0, c1)) {
                p.y = r + 1 + 0.001
                p.vy = 0
            }
        }

        // falling out of the level
        if (p.y > app.rows) { app.die(); return }

        // spikes, flag and coins
        const pc0 = Math.floor(p.x), pc1 = Math.floor(p.x + app.pw - 0.001)
        const pr0 = Math.floor(p.y), pr1 = Math.floor(p.y + app.ph - 0.001)
        for (let r = pr0; r <= pr1; ++r)
            for (let c = pc0; c <= pc1; ++c) {
                const ch = cell(c, r)
                if (ch === "S") { app.die(); return }
                if (ch === "G" && c === app.goal.c && r === app.goal.r) { app.nextLevel(); return }
            }
        for (let i = 0; i < app.coinList.length; ++i) {
            const k = app.coinList[i]
            if (!k.alive) continue
            if (overlap(p.x, p.y, app.pw, app.ph, k.c + 0.25, k.r + 0.25, 0.5, 0.5)) {
                k.alive = false
                app.coins += 1
                app.levelCoins += 1
                Audio.playSound("sounds/coin.wav", 0.5)
            }
        }

        // enemies: walk, turn at walls and ledges, stomp or hurt
        for (let i = 0; i < app.enemyList.length; ++i) {
            const e = app.enemyList[i]
            if (!e.alive) continue
            e.x += e.dir * app.enemySpeed * dt
            const feet = Math.floor(e.y + app.enemyH)
            const mid = Math.floor(e.y + app.enemyH / 2)
            const front = e.dir > 0 ? Math.floor(e.x + app.enemyH + 0.001) : Math.floor(e.x - 0.001)
            if (solid(front, mid) || !solid(front, feet)) {
                e.dir = -e.dir
                e.x += e.dir * app.enemySpeed * dt * 2
            }
            if (overlap(p.x, p.y, app.pw, app.ph, e.x, e.y, app.enemyH, app.enemyH)) {
                const stomp = p.vy > 0 && (p.y + app.ph) - e.y < 0.45
                if (stomp) {
                    e.alive = false
                    p.vy = app.jumpSpeed * 0.6
                    Audio.playSound("sounds/coin.wav", 0.6)
                } else {
                    app.die()
                    return
                }
            }
        }

        // camera follows the player and stays inside the level
        const view = field.width / app.tile
        const target = p.x - view * 0.4
        app.camX = Math.max(0, Math.min(Math.max(0, app.cols - view), target))
    }

    function overlap(ax, ay, aw, ah, bx, by, bw, bh) {
        return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by
    }

    // ---- touch area and HUD ---------------------------------------------
    Item {
        id: field
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: app.u * 5
        anchors.bottom: parent.bottom
        anchors.bottomMargin: app.u * 11
        clip: true

        Item {
            id: world
            x: -app.camX * app.tile
            width: app.cols * app.tile
            height: field.height

            Repeater {
                model: app.solidRuns
                Rectangle {
                    x: modelData.c * app.tile
                    y: modelData.r * app.tile
                    width: modelData.w * app.tile
                    height: app.tile
                    color: "#4a4a6a"
                }
            }
            Repeater {
                model: app.spikes
                Rectangle {
                    x: modelData.c * app.tile + app.tile * 0.1
                    y: modelData.r * app.tile + app.tile * 0.5
                    width: app.tile * 0.8
                    height: app.tile * 0.5
                    color: "#d9534f"
                }
            }
            Repeater {
                model: app.coinList
                Rectangle {
                    x: modelData.c * app.tile + app.tile * 0.25
                    y: modelData.r * app.tile + app.tile * 0.25
                    width: app.tile * 0.5
                    height: width
                    radius: width / 2
                    color: "#f5c542"
                    visible: app.frame >= 0 && modelData.alive
                }
            }
            Repeater {
                model: app.enemyList
                Rectangle {
                    x: app.frame >= 0 ? modelData.x * app.tile : 0
                    y: app.frame >= 0 ? modelData.y * app.tile : 0
                    width: app.enemyH * app.tile
                    height: width
                    radius: app.tile * 0.15
                    color: "#8e44ad"
                    visible: app.frame >= 0 && modelData.alive
                }
            }
            Rectangle {
                x: app.goal.c * app.tile + app.tile * 0.2
                y: (app.goal.r - 2) * app.tile
                width: app.tile * 0.15
                height: app.tile * 2.5
                color: "#dddddd"
                Rectangle {
                    x: parent.width
                    y: 0
                    width: app.tile * 0.6
                    height: app.tile * 0.5
                    color: "#2ecc71"
                }
            }
            Rectangle {
                x: app.frame >= 0 ? app.pl.x * app.tile : 0
                y: app.frame >= 0 ? app.pl.y * app.tile : 0
                width: app.pw * app.tile
                height: app.ph * app.tile
                radius: app.tile * 0.15
                color: app.frame >= 0 && app.lives < 3 ? "#ffb347" : "#5dade2"
            }
        }
    }

    Label {
        anchors.top: parent.top
        anchors.topMargin: app.u * 1.5
        anchors.horizontalCenter: parent.horizontalCenter
        text: "مرحله " + (app.levelIndex + 1) + "   سکه " + app.coins + "   جان " + app.lives
    }

    Text {
        anchors.centerIn: field
        visible: app.banner.length > 0
        text: app.banner
        color: "#ffffff"
        font.pixelSize: app.u * 1.6
        font.bold: true
        style: Text.Outline
        styleColor: "#000000"
    }

    // on-screen buttons for touch screens
    Rectangle {
        id: leftBtn
        anchors.left: parent.left
        anchors.leftMargin: app.u
        anchors.bottom: parent.bottom
        anchors.bottomMargin: app.u
        width: app.u * 7; height: app.u * 7; radius: width / 2
        color: app.tLeft ? "#ffffff" : "#33ffffff"
        MouseArea {
            anchors.fill: parent
            onPressed: app.tLeft = true
            onReleased: app.tLeft = false
            onCanceled: app.tLeft = false
        }
    }
    Rectangle {
        id: rightBtn
        anchors.left: leftBtn.right
        anchors.leftMargin: app.u * 0.8
        anchors.bottom: parent.bottom
        anchors.bottomMargin: app.u
        width: app.u * 7; height: app.u * 7; radius: width / 2
        color: app.tRight ? "#ffffff" : "#33ffffff"
        MouseArea {
            anchors.fill: parent
            onPressed: app.tRight = true
            onReleased: app.tRight = false
            onCanceled: app.tRight = false
        }
    }
    Rectangle {
        id: jumpBtn
        anchors.right: parent.right
        anchors.rightMargin: app.u
        anchors.bottom: parent.bottom
        anchors.bottomMargin: app.u
        width: app.u * 8; height: app.u * 8; radius: width / 2
        color: app.tJump ? "#ffffff" : "#334caf50"
        MouseArea {
            anchors.fill: parent
            onPressed: app.tJump = true
            onReleased: app.tJump = false
            onCanceled: app.tJump = false
        }
    }

    GameLoop {
        id: loop
        anchors.fill: parent
        onTick: function (dt) {
            if (app.won) {
                if (loop.action && !app.pl.jumpWas) {
                    app.won = false
                    app.levelIndex = 0
                    app.lives = 3
                    app.coins = 0
                    app.loadLevel(0)
                }
                app.pl.jumpWas = loop.action
                return
            }
            if (app.paused) return
            const left = loop.goLeft || app.tLeft
            const right = loop.goRight || app.tRight
            const jump = loop.action || app.tJump
            // a fixed step keeps the speed the same on any screen and any frame rate
            app.step(dt, left, right, jump)
            app.frame++
        }
    }

    Component.onCompleted: {
        app.loadLevel(0)
        Audio.playMusic("sounds/music.wav", true, 0.2)
    }
}
