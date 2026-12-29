// Dash: a side-scrolling platform game in the spirit of classic Mario games.
//   Move: arrows or the gamepad stick.    Jump: Space, Enter or gamepad button 0.
//   Hold the jump button for a higher jump. Stomp on goombas to defeat them.
//   Hit a ? block from below for a coin. Reach the flag pole to finish a level.
// You start with five lives. When they run out you continue from the same level.
import QtQuick
import Caspian

CaspianApp {
    id: app
    title: "پرش"

    readonly property var levels: [["..................................................", "..................................................", "...............................................G..", "...............................................G..", "...............................................G..", ".........................C.....................G..", ".........CCC........CCCCC......................G..", ".........?B?........B?BB?...............||.....G..", "......||.................||.............||.....G..", "P.....||...............E.||.C.........E.||CCCE.G..", "##############..###############..#################", "##############..###############..#################"], ["..................................................", "..................................................", "...............................................G..", "...............................................G..", "...............................................G..", "...............................................G..", "...CCCCC........CCCC...........................G..", "....B?B?B........??.........BBB||........?B?...G..", "........||.....................||...........||.G..", "P.......||E.........E......CCCC||.........E.||.G..", "############..########...##########..#############", "############..########...##########..#############"], ["..................................................", "..................................................", "...............................................G..", "...............................................G..", "...............................................G..", "...............................................G..", ".................................CCC...........G..", "..CCCCCC...........B...............?.||........G..", ".....||..........BB..||..........BBB.||......BBG..", "P....||.E......BB..E.||............E.||......E.G..", "##########..##############...###########..########", "##########..##############...###########..########"]]

    // ---- game state ----
    property int levelIndex: 0
    property int lives: 5
    property int coins: 0
    property int levelCoins: 0
    property bool won: false
    property bool paused: false
    property string banner: ""
    property string pendingAction: ""
    property int frame: 0               // bumped every tick so bindings refresh
    property real camX: 0               // tiles
    property bool tLeft: false
    property bool tRight: false
    property bool tJump: false

    // ---- layout ----
    readonly property real tile: Math.max(6, field.height / 12)
    property int cols: 0
    property int rows: 12
    property var grid: []
    property var runs: []               // merged bricks for drawing
    property int runsVersion: 0
    property var coinList: []
    property var enemyList: []
    property var spikes: []
    property var goal: ({ c: 0, r: 0 })

    // ---- physics (tiles and seconds) ----
    readonly property real gravity: 34
    readonly property real maxFall: 24
    readonly property real runSpeed: 8
    readonly property real jumpSpeed: -14
    readonly property real jumpCut: 0.45   // rising speed is cut when jump is released early
    readonly property real pw: 0.8
    readonly property real ph: 0.9
    readonly property real enemySpeed: 1.6
    readonly property real enemySize: 0.8
    readonly property real coyoteTime: 0.12
    readonly property real bufferTime: 0.15

    property var pl: ({ x: 0, y: 0, vx: 0, vy: 0, ground: false, coyote: 0, buffer: 0, inv: 0, jumpWas: true })

    // ---- helpers ----
    function cell(c, r) {
        if (r < 0 || r >= app.rows) return "."
        if (c < 0 || c >= app.cols) return "#"
        return app.grid[r].charAt(c)
    }
    function isSolid(ch) { return ch === "#" || ch === "B" || ch === "?" || ch === "X" || ch === "|" }
    function solid(c, r) { return isSolid(cell(c, r)) }
    function setCell(c, r, ch) {
        app.grid = app.grid.map(function (s, i) { return i === r ? s.substring(0, c) + ch + s.substring(c + 1) : s })
        app.runsVersion++
    }

    function buildRuns() {
        const out = []
        for (let r = 0; r < app.grid.length; ++r) {
            const s = app.grid[r]
            let c = 0
            while (c < s.length) {
                const ch = s.charAt(c)
                if (!app.isSolid(ch)) { c++; continue }
                let e = c
                while (e < s.length && s.charAt(e) === ch) e++
                out.push({ c: c, r: r, w: e - c, k: ch, top: r === 0 || !app.isSolid(app.grid[r - 1].charAt(c)) })
                c = e
            }
        }
        app.runs = out
    }

    function loadLevel(i) {
        const raw = app.levels[i]
        let w = 0
        for (let k = 0; k < raw.length; ++k) w = Math.max(w, raw[k].length)
        app.grid = raw.map(function (s) { return s + ".".repeat(w - s.length) })
        app.cols = w
        app.rows = app.grid.length

        const coins = [], enemies = [], spikes = []
        let start = { c: 1, r: 9 }
        for (let r = 0; r < app.rows; ++r)
            for (let c = 0; c < w; ++c) {
                const ch = app.grid[r].charAt(c)
                if (ch === "C") coins.push({ c: c, r: r, alive: true })
                else if (ch === "E") enemies.push({ x: c + 0.1, y: r + 1 - app.enemySize, dir: -1, alive: true })
                else if (ch === "P") start = { c: c, r: r }
                else if (ch === "G") app.goal = { c: c, r: r }
            }
        app.coinList = coins
        app.enemyList = enemies
        app.spikes = spikes
        app.levelCoins = 0
        app.camX = 0
        app.pl = { x: start.c, y: start.r + 1 - app.ph, vx: 0, vy: 0, ground: false,
                   coyote: 0, buffer: 0, inv: 2.0, jumpWas: true }
        app.buildRuns()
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
    function overlap(ax, ay, aw, ah, bx, by, bw, bh) {
        return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by
    }

    // ---- life, levels and banners ----
    function hurt() {
        const p = app.pl
        if (p.inv > 0) return
        Audio.playSound("sounds/hurt.wav", 0.7)
        app.lives -= 1
        if (app.lives > 0) {
            app.coins -= app.levelCoins
            app.loadLevel(app.levelIndex)
        } else {
            app.showBanner("بازی تمام شد - از همین مرحله ادامه می‌دهی", "continue")
        }
    }

    // falling into a pit ignores invulnerability, otherwise the player would fall forever
    function pitDeath() {
        Audio.playSound("sounds/hurt.wav", 0.7)
        app.lives -= 1
        if (app.lives > 0) {
            app.coins -= app.levelCoins
            app.loadLevel(app.levelIndex)
        } else {
            app.showBanner("بازی تمام شد - از همین مرحله ادامه می‌دهی", "continue")
        }
    }

    function clearLevel() {
        Audio.playSound("sounds/win.wav", 0.8)
        if (app.levelIndex + 1 >= app.levels.length) {
            app.won = true
            app.showBanner("تمام شد! دکمه‌ی پرش را بزن تا از اول شروع کنی", "")
            return
        }
        app.showBanner("مرحله " + (app.levelIndex + 2), "next")
    }

    function showBanner(text, action) {
        app.banner = text
        app.pendingAction = action
        app.paused = true
        bannerTimer.restart()
    }

    Timer {
        id: bannerTimer
        interval: 1800
        onTriggered: {
            app.banner = ""
            const a = app.pendingAction
            app.pendingAction = ""
            if (a === "next") {
                app.levelIndex += 1
                app.loadLevel(app.levelIndex)
            } else if (a === "continue") {
                app.lives = 5
                app.coins -= app.levelCoins
                app.loadLevel(app.levelIndex)
            }
            app.paused = false
        }
    }

    // ---- one physics step (fixed) ----
    function step(dt, left, right, jump) {
        const p = app.pl

        // timers
        if (p.inv > 0) p.inv = Math.max(0, p.inv - dt)
        if (p.ground) p.coyote = app.coyoteTime
        else p.coyote = Math.max(0, p.coyote - dt)

        // jump: pressed now starts a buffered jump
        const pressed = jump && !p.jumpWas
        if (pressed) p.buffer = app.bufferTime
        else p.buffer = Math.max(0, p.buffer - dt)
        if (p.buffer > 0 && (p.ground || p.coyote > 0)) {
            p.vy = app.jumpSpeed
            p.ground = false
            p.coyote = 0
            p.buffer = 0
            Audio.playSound("sounds/jump.wav", 0.6)
        }
        // letting go early shortens the jump
        if (!jump && p.vy < 0) p.vy *= app.jumpCut
        p.jumpWas = jump

        // horizontal
        p.vx = ((right ? 1 : 0) - (left ? 1 : 0)) * app.runSpeed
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
        p.x = Math.max(0, Math.min(app.cols - app.pw, p.x))

        // vertical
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
                // hitting a ? block from below gives a coin
                for (let c = c0; c <= c1; ++c) {
                    if (cell(c, r) === "?") {
                        app.setCell(c, r, "X")
                        app.coins += 1
                        app.levelCoins += 1
                        Audio.playSound("sounds/coin.wav", 0.5)
                    }
                }
                p.y = r + 1 + 0.001
                p.vy = 0
            }
        }

        // falling into a pit
        if (p.y > app.rows) { app.pitDeath(); return }

        // flag pole
        const pc0 = Math.floor(p.x), pc1 = Math.floor(p.x + app.pw - 0.001)
        const pr0 = Math.floor(p.y), pr1 = Math.floor(p.y + app.ph - 0.001)
        for (let r = pr0; r <= pr1; ++r)
            for (let c = pc0; c <= pc1; ++c)
                if (cell(c, r) === "G") { app.clearLevel(); return }

        // coins
        for (let i = 0; i < app.coinList.length; ++i) {
            const k = app.coinList[i]
            if (k.alive && overlap(p.x, p.y, app.pw, app.ph, k.c + 0.25, k.r + 0.25, 0.5, 0.5)) {
                k.alive = false
                app.coins += 1
                app.levelCoins += 1
                Audio.playSound("sounds/coin.wav", 0.5)
            }
        }

        // goombas: walk, turn at walls and ledges; stomp or get hurt
        for (let i = 0; i < app.enemyList.length; ++i) {
            const e = app.enemyList[i]
            if (!e.alive) continue
            e.x += e.dir * app.enemySpeed * dt
            const feet = Math.floor(e.y + app.enemySize)
            const mid = Math.floor(e.y + app.enemySize / 2)
            const front = e.dir > 0 ? Math.floor(e.x + app.enemySize + 0.001) : Math.floor(e.x - 0.001)
            if (solid(front, mid) || !solid(front, feet)) e.dir = -e.dir
            if (overlap(p.x + 0.1, p.y, app.pw - 0.2, app.ph, e.x + 0.1, e.y, app.enemySize - 0.2, app.enemySize)) {
                const stomp = p.vy > 0 && (p.y + app.ph) - e.y < 0.6
                if (stomp) {
                    e.alive = false
                    p.vy = app.jumpSpeed * 0.55
                    Audio.playSound("sounds/coin.wav", 0.6)
                } else if (p.inv <= 0) {
                    app.hurt()
                    return
                }
            }
        }

        // camera: keep the player about 40% from the left
        const view = field.width / app.tile
        app.camX = Math.max(0, Math.min(Math.max(0, app.cols - view), p.x - view * 0.4))
    }

    // ---- scene ----
    Rectangle {
        anchors.fill: parent
        color: "#5c94fc"
    }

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

            // decorative clouds (static)
            Repeater {
                model: 9
                Rectangle {
                    x: (index * 6 + 2) * app.tile
                    y: (1 + (index % 3)) * app.tile
                    width: app.tile * 3
                    height: app.tile * 1.1
                    radius: height / 2
                    color: "#ffffff"
                    opacity: 0.9
                }
            }

            // ground, blocks and pipes, merged into bars
            Repeater {
                model: app.runsVersion >= 0 ? app.runs : []
                Rectangle {
                    x: modelData.c * app.tile
                    y: modelData.r * app.tile
                    width: modelData.w * app.tile
                    height: app.tile
                    color: modelData.k === "#" ? "#b5562b"
                         : modelData.k === "|" ? "#2e9e3a"
                         : modelData.k === "?" ? "#f7b500"
                         : modelData.k === "B" ? "#c76a2e"
                         : "#8a7a5a"
                    border.width: modelData.k === "#" ? 0 : 1
                    border.color: "#00000040"
                    // grass on top of the ground
                    Rectangle {
                        visible: modelData.k === "#" && modelData.top
                        width: parent.width
                        height: app.tile * 0.2
                        color: "#3cb043"
                    }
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
                    color: "#ffd700"
                    visible: app.frame >= 0 && modelData.alive
                }
            }

            Repeater {
                model: app.enemyList
                Rectangle {
                    x: app.frame >= 0 ? modelData.x * app.tile : 0
                    y: app.frame >= 0 ? modelData.y * app.tile : 0
                    width: app.enemySize * app.tile
                    height: width
                    radius: width * 0.4
                    color: "#8b4513"
                    visible: app.frame >= 0 && modelData.alive
                    Rectangle {                       // eyes
                        x: parent.width * 0.2; y: parent.height * 0.3
                        width: parent.width * 0.6; height: parent.height * 0.25
                        radius: height / 2
                        color: "#ffffff"
                    }
                }
            }

            // flag pole and flag
            Rectangle {
                x: app.goal.c * app.tile + app.tile * 0.45
                y: (app.goal.r - 7) * app.tile
                width: app.tile * 0.12
                height: 8 * app.tile
                color: "#dddddd"
            }
            Rectangle {
                x: app.goal.c * app.tile + app.tile * 0.57
                y: (app.goal.r - 7) * app.tile
                width: app.tile * 0.8
                height: app.tile * 0.6
                color: "#2ecc71"
            }

            // the player: red cap, blue body; blinks while invulnerable
            Item {
                x: app.frame >= 0 ? app.pl.x * app.tile : 0
                y: app.frame >= 0 ? app.pl.y * app.tile : 0
                width: app.pw * app.tile
                height: app.ph * app.tile
                opacity: (app.frame >= 0 && app.pl.inv > 0 && Math.floor(app.frame / 4) % 2 === 0) ? 0.35 : 1
                Rectangle {
                    anchors.fill: parent
                    anchors.topMargin: parent.height * 0.25
                    radius: width * 0.2
                    color: "#2d5fd8"
                }
                Rectangle {
                    width: parent.width
                    height: parent.height * 0.3
                    radius: width * 0.3
                    color: "#e52521"
                }
            }
        }
    }

    Label {
        anchors.top: parent.top
        anchors.topMargin: app.u * 1.5
        anchors.horizontalCenter: parent.horizontalCenter
        text: "۱-" + (app.levelIndex + 1) + "   سکه " + app.coins + "   جان " + app.lives
    }

    Text {
        anchors.centerIn: field
        visible: app.banner.length > 0
        text: app.banner
        color: "#ffffff"
        font.pixelSize: app.u * 1.4
        font.bold: true
        style: Text.Outline
        styleColor: "#000000"
        horizontalAlignment: Text.AlignHCenter
        width: field.width
        wrapMode: Text.WordWrap
    }

    // on-screen controls for touch screens
    Rectangle {
        id: leftBtn
        anchors.left: parent.left
        anchors.leftMargin: app.u
        anchors.bottom: parent.bottom
        anchors.bottomMargin: app.u
        width: app.u * 7; height: app.u * 7; radius: width / 2
        color: app.tLeft ? "#ffffff" : "#55ffffff"
        MouseArea { anchors.fill: parent; onPressed: app.tLeft = true; onReleased: app.tLeft = false; onCanceled: app.tLeft = false }
    }
    Rectangle {
        id: rightBtn
        anchors.left: leftBtn.right
        anchors.leftMargin: app.u * 0.8
        anchors.bottom: parent.bottom
        anchors.bottomMargin: app.u
        width: app.u * 7; height: app.u * 7; radius: width / 2
        color: app.tRight ? "#ffffff" : "#55ffffff"
        MouseArea { anchors.fill: parent; onPressed: app.tRight = true; onReleased: app.tRight = false; onCanceled: app.tRight = false }
    }
    Rectangle {
        id: jumpBtn
        anchors.right: parent.right
        anchors.rightMargin: app.u
        anchors.bottom: parent.bottom
        anchors.bottomMargin: app.u
        width: app.u * 8; height: app.u * 8; radius: width / 2
        color: app.tJump ? "#ffffff" : "#55e52521"
        MouseArea { anchors.fill: parent; onPressed: app.tJump = true; onReleased: app.tJump = false; onCanceled: app.tJump = false }
    }

    GameLoop {
        id: loop
        anchors.fill: parent
        onTick: function (dt) {
            const jump = loop.action || app.tJump
            if (app.won) {
                if (jump && !app.pl.jumpWas) {
                    app.won = false
                    app.levelIndex = 0
                    app.lives = 5
                    app.coins = 0
                    app.banner = ""
                    app.paused = false
                    app.loadLevel(0)
                }
                app.pl.jumpWas = jump
                return
            }
            if (app.paused) { app.pl.jumpWas = jump; return }
            const left = loop.goLeft || app.tLeft
            const right = loop.goRight || app.tRight
            // a fixed step keeps the game the same speed on any screen
            app.step(dt, left, right, jump)
            app.frame++
        }
    }

    Component.onCompleted: {
        app.loadLevel(0)
        Audio.playMusic("sounds/music.wav", true, 0.2)
    }
}
