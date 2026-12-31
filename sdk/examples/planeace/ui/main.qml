// Sky Ace: a vertical shooter.
//   Fly: drag your finger, or use the arrow keys / left stick.
//   Shooting is automatic. Collect blue (double shot) and green (shield) power-ups.
//   Kill enemies in a row to raise your combo (up to x5).
//   Every wave ends with a boss. Beat it to reach the next, harder wave.
// Lives: 3. Your best score is saved on this device.
import QtQuick
import Caspian

CaspianApp {
    id: app
    title: "Sky Ace"

    // ---- playfield: 100 x 150 units, scaled to fit and centred ----
    readonly property real unit: Math.min(field.width / 100, field.height / 150)
    readonly property real ox: (field.width - 100 * unit) / 2
    readonly property real oy: (field.height - 150 * unit) / 2
    function toX(u) { return ox + u * unit }
    function toY(u) { return oy + u * unit }
    // sound is optional: a missing audio device must never break a frame
    function sfx(file, volume) {
        try { Audio.playSound(file, volume) } catch (e) { }
    }
    function clamp(v, a, b) { return v < a ? a : (v > b ? b : v) }

    // ---- state ----
    property int frame: 0               // bumped every tick so bindings refresh
    property int phase: 0               // 0 title, 1 playing, 2 game over
    property int score: 0
    property int best: Storage.load("best", 0)
    property int lives: 3
    property int wave: 1
    property int kills: 0
    property int killsForBoss: 12
    property int combo: 0
    property real comboTimer: 0
    property real shake: 0
    property real invul: 0
    property real shield: 0
    property real dbl: 0
    property real shakeX: 0
    property string banner: ""
    property real bannerT: 0
    property bool lastAction: false
    property var boss: null

    // ---- player ----
    property real px: 50
    property real py: 128
    property real fingerX: 50
    property real fingerY: 128
    property bool touching: false
    property real fireT: 0
    property real spawnT: 1
    readonly property int mult: Math.min(5, 1 + Math.floor(combo / 5))

    // ---- objects (updated in place, drawn through Repeaters) ----
    property var bullets: []   // {x, y}
    property var enemies: []   // {x, y, type, hp, t, fireT, w, h}
    property var shots: []     // {x, y, vx, vy}
    property var pickups: []   // {x, y, kind}
    property var booms: []     // {x, y, t, dur, big}
    property var clouds: []    // {x, y, s}

    Component.onCompleted: {
        var c = []
        for (var i = 0; i < 9; i++)
            c.push({ x: Math.random() * 100, y: Math.random() * 150, s: 0.6 + Math.random() * 0.8 })
        clouds = c
        // start the audio pipeline now, silently, so the first shot does not stall
        sfx("sounds/shoot.wav", 0)
        sfx("sounds/boom.wav", 0)
        sfx("sounds/pickup.wav", 0)
    }

    function restart() {
        score = 0; lives = 3; wave = 1; kills = 0; killsForBoss = 12
        combo = 0; comboTimer = 0; shake = 0; invul = 1.5; shield = 0; dbl = 0
        px = 50; py = 128; boss = null
        bullets = []; enemies = []; shots = []; pickups = []; booms = []
        fireT = 0; spawnT = 1
        phase = 1
        showBanner("WAVE 1")
    }

    function showBanner(text) { banner = text; bannerT = 2.2 }

    function boom(x, y, big) {
        if (booms.length > 24) return
        booms.push({ x: x, y: y, t: 0, dur: big ? 0.7 : 0.35, big: big })
        Audio.playSound("sounds/boom.wav", big ? 0.6 : 0.35)
    }

    function hitPlayer() {
        if (shield > 0) { shield = 0; invul = 1.0; boom(px, py, false); return }
        if (invul > 0) return
        lives -= 1
        combo = 0; comboTimer = 0
        shake = 0.35; invul = 1.6
        boom(px, py, true)
        sfx("sounds/hurt.wav", 0.7)
        if (lives <= 0) {
            phase = 2
            if (score > best) { best = score; Storage.save("best", best) }
        }
    }

    function addKill(x, y, points) {
        combo += 1
        comboTimer = 3.0
        score += points * mult
        kills += 1
        boom(x, y, false)
        if (Math.random() < 0.14 && pickups.length < 4)
            pickups.push({ x: x, y: y, kind: Math.random() < 0.5 ? "double" : "shield" })
    }

    function spawnEnemy() {
        if (enemies.length >= 20) return
        var r = Math.random()
        var type = (wave >= 2 && r < 0.2) ? 2 : (r < 0.55 ? 0 : 1)
        var spd = 11 + wave * 1.2
        enemies.push({
            x: 8 + Math.random() * 84, y: -6, type: type, hp: type === 1 ? 2 : 1,
            t: Math.random() * 6, fireT: 1 + Math.random(), baseX: 0, spd: spd,
            w: type === 1 ? 3.6 : 3.0, h: 2.8
        })
        enemies[enemies.length - 1].baseX = enemies[enemies.length - 1].x
    }

    function fireAt(x, y, dx, dy, speed) {
        if (shots.length >= 60) return
        var len = Math.sqrt(dx * dx + dy * dy) || 1
        shots.push({ x: x, y: y, vx: dx / len * speed, vy: dy / len * speed })
    }

    function startBoss() {
        bossActive = true
        boss = { x: 50, y: -16, hp: 18 + wave * 6, maxhp: 18 + wave * 6, t: 0, fireT: 1.5, flash: 0 }
        showBanner("BOSS")
    }
    property bool bossActive: false

    function killBoss() {
        bossActive = false
        for (var i = 0; i < 6; i++) boom(boss.x + (Math.random() - 0.5) * 18, boss.y + (Math.random() - 0.5) * 8, true)
        score += 1000 * mult
        boss = null
        wave += 1
        killsForBoss = kills + 12 + wave * 2
        pickups.push({ x: 35, y: 40, kind: "double" })
        pickups.push({ x: 65, y: 40, kind: "shield" })
        sfx("sounds/win.wav", 0.7)
        showBanner("WAVE " + wave)
    }

    function step(dt) {
        // ---- player movement: drag, or keys / stick ----
        var kx = (loop.goRight ? 1 : 0) - (loop.goLeft ? 1 : 0)
        var ky = (loop.goDown ? 1 : 0) - (loop.goUp ? 1 : 0)
        if (kx || ky) {
            touching = false
            px += kx * 70 * dt
            py += ky * 70 * dt
        } else if (touching) {
            px += (fingerX - px) * Math.min(1, dt * 14)
            py += (fingerY - py) * Math.min(1, dt * 14)
        }
        px = clamp(px, 4, 96)
        py = clamp(py, 18, 146)

        // ---- timers ----
        invul = Math.max(0, invul - dt)
        shield = Math.max(0, shield - dt)
        dbl = Math.max(0, dbl - dt)
        comboTimer = Math.max(0, comboTimer - dt)
        if (comboTimer === 0 && combo > 0) combo = 0
        bannerT = Math.max(0, bannerT - dt)
        shake = Math.max(0, shake - dt)

        // ---- shooting (automatic) ----
        fireT -= dt
        if (fireT <= 0) {
            fireT = 0.17
            if (bullets.length < 60) {
                bullets.push({ x: px, y: py - 3 })
                if (dbl > 0 && bullets.length < 59) {
                    bullets.push({ x: px - 3, y: py - 1 })
                    bullets.push({ x: px + 3, y: py - 1 })
                }
            }
            sfx("sounds/shoot.wav", 0.18)
        }

        // ---- spawning ----
        if (!bossActive) {
            spawnT -= dt
            if (spawnT <= 0) {
                spawnT = Math.max(0.45, 1.25 - wave * 0.1)
                spawnEnemy()
            }
            if (kills >= killsForBoss) startBoss()
        }

        // ---- player bullets move ----
        for (var i = bullets.length - 1; i >= 0; i--) {
            bullets[i].y -= 110 * dt
            if (bullets[i].y < -4) bullets.splice(i, 1)
        }

        // ---- enemies ----
        for (var j = enemies.length - 1; j >= 0; j--) {
            var e = enemies[j]
            e.t += dt
            if (e.type === 0) {
                e.y += e.spd * 0.9 * dt
                e.x = e.baseX + Math.sin(e.t * 2.6) * 14
            } else if (e.type === 1) {
                e.y += e.spd * 0.45 * dt
                e.x = e.baseX + Math.sin(e.t * 1.1) * 8
                e.fireT -= dt
                if (e.fireT <= 0 && e.y > 0 && e.y < 110) {
                    e.fireT = Math.max(0.8, 1.9 - wave * 0.1)
                    fireAt(e.x, e.y + 3, px - e.x, py - e.y, 34)
                }
            } else {
                e.y += e.spd * 0.7 * dt
                e.x += clamp(px - e.x, -1, 1) * 16 * dt
            }
            if (e.y > 158) enemies.splice(j, 1)
        }

        // ---- boss ----
        if (boss) {
            boss.t += dt
            boss.flash = Math.max(0, boss.flash - dt)
            if (boss.y < 22) boss.y += 14 * dt
            boss.x = 50 + Math.sin(boss.t * 0.9) * 30
            boss.fireT -= dt
            if (boss.fireT <= 0 && boss.y >= 20) {
                boss.fireT = Math.max(0.7, 1.4 - wave * 0.1)
                for (var k = -2; k <= 2; k++) {
                    var a = k * 0.24
                    fireAt(boss.x, boss.y + 6, Math.sin(a) * 40, Math.cos(a) * 40, 40)
                }
            }
        }

        // ---- enemy shots ----
        for (var s = shots.length - 1; s >= 0; s--) {
            shots[s].x += shots[s].vx * dt
            shots[s].y += shots[s].vy * dt
            if (shots[s].y > 158 || shots[s].y < -4 || shots[s].x < -4 || shots[s].x > 104) shots.splice(s, 1)
        }

        // ---- pickups drift down ----
        for (var p = pickups.length - 1; p >= 0; p--) {
            pickups[p].y += 10 * dt
            if (pickups[p].y > 158) pickups.splice(p, 1)
        }

        // ---- collisions: player bullets vs enemies and boss ----
        for (var b = bullets.length - 1; b >= 0; b--) {
            var hit = false
            for (var q = enemies.length - 1; q >= 0 && !hit; q--) {
                var en = enemies[q]
                if (Math.abs(bullets[b].x - en.x) < en.w && Math.abs(bullets[b].y - en.y) < en.h) {
                    hit = true
                    en.hp -= 1
                    if (en.hp <= 0) {
                        addKill(en.x, en.y, en.type === 1 ? 250 : (en.type === 2 ? 200 : 100))
                        enemies.splice(q, 1)
                    }
                }
            }
            if (!hit && boss && Math.abs(bullets[b].x - boss.x) < 10 && Math.abs(bullets[b].y - boss.y) < 6) {
                hit = true
                boss.hp -= 1
                boss.flash = 0.06
                if (boss.hp <= 0) killBoss()
            }
            if (hit) bullets.splice(b, 1)
        }

        // ---- collisions: enemies and shots vs player ----
        for (var c = enemies.length - 1; c >= 0; c--) {
            if (Math.abs(enemies[c].x - px) < enemies[c].w + 2 && Math.abs(enemies[c].y - py) < enemies[c].h + 2.4) {
                var kamikaze = enemies[c].type === 2
                if (kamikaze) boom(enemies[c].x, enemies[c].y, false)
                enemies.splice(c, 1)
                hitPlayer()
            }
        }
        for (var d = shots.length - 1; d >= 0; d--) {
            if (Math.abs(shots[d].x - px) < 2.2 && Math.abs(shots[d].y - py) < 2.6) {
                shots.splice(d, 1)
                hitPlayer()
            }
        }
        if (boss && Math.abs(boss.x - px) < 10 && Math.abs(boss.y - py) < 7) hitPlayer()

        // ---- pickups vs player ----
        for (var g = pickups.length - 1; g >= 0; g--) {
            var pk = pickups[g]
            if (Math.abs(pk.x - px) < 4 && Math.abs(pk.y - py) < 4) {
                if (pk.kind === "double") { dbl = 8; showBanner("DOUBLE SHOT") }
                else { shield = 6; showBanner("SHIELD") }
                sfx("sounds/pickup.wav", 0.6)
                pickups.splice(g, 1)
            }
        }

        // ---- clouds drift down; explosions grow and fade ----
        for (var cl = 0; cl < clouds.length; cl++) {
            clouds[cl].y += (6 + wave * 1.5) * clouds[cl].s * dt
            if (clouds[cl].y > 160) { clouds[cl].y = -12; clouds[cl].x = Math.random() * 100 }
        }
        for (var bo = booms.length - 1; bo >= 0; bo--) {
            booms[bo].t += dt
            if (booms[bo].t >= booms[bo].dur) booms.splice(bo, 1)
        }

        shakeX = shake > 0 ? (Math.random() - 0.5) * 2.4 * unit * (shake / 0.35) : 0
    }

    // ---- loop ----
    GameLoop {
        id: loop
        onTick: function (dt) {
            if (app.phase === 1) app.step(dt)
            var go = loop.action
            if (go && !app.lastAction && app.phase !== 1) app.restart()
            app.lastAction = go
            app.frame += 1
        }
    }

    // ---- HUD above the playfield ----
    Item {
        id: hud
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 6
        height: 44
        Text {
            anchors.left: parent.left; anchors.leftMargin: 14; anchors.top: parent.top
            text: "SCORE " + app.score
            color: "white"; font.pixelSize: 20; font.bold: true
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 14; anchors.top: parent.top
            text: "BEST " + app.best
            color: "#ffd166"; font.pixelSize: 20; font.bold: true
        }
        Text {
            anchors.left: parent.left; anchors.leftMargin: 14; anchors.bottom: parent.bottom
            text: "LIVES " + app.lives + "   WAVE " + app.wave
            color: "#bde0fe"; font.pixelSize: 16
        }
        Text {
            anchors.right: parent.right; anchors.rightMargin: 14; anchors.bottom: parent.bottom
            visible: app.mult > 1
            text: "x" + app.mult + " COMBO"
            color: "#ef476f"; font.pixelSize: 18; font.bold: true
        }
    }

    // ---- playfield ----
    Item {
        id: field
        anchors.top: hud.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        clip: true

        // flat colours: a gradient needs its own shader, compiled on first draw
        Rectangle { anchors.fill: parent; color: "#123a5e" }
        Rectangle { anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
            height: parent.height * 0.5; color: "#1d5a85" }

        MouseArea {
            anchors.fill: parent
            onPressed: function (mouse) {
                if (app.phase !== 1) { app.restart(); return }
                app.touching = true
                app.fingerX = clamp((mouse.x - app.ox) / app.unit, 4, 96)
                app.fingerY = clamp((mouse.y - app.oy) / app.unit, 18, 146)
            }
            onPositionChanged: function (mouse) {
                if (!app.touching) return
                app.fingerX = clamp((mouse.x - app.ox) / app.unit, 4, 96)
                app.fingerY = clamp((mouse.y - app.oy) / app.unit, 18, 146)
            }
            onReleased: app.touching = false
            onCanceled: app.touching = false
        }

        Item {
            id: world
            anchors.fill: parent
            x: app.shakeX

            // clouds
            Repeater {
                model: 9
                Rectangle {
                    width: 18 * app.unit * (app.clouds[index] ? app.clouds[index].s : 1)
                    height: 6 * app.unit * (app.clouds[index] ? app.clouds[index].s : 1)
                    radius: height / 2
                    color: "white"
                    opacity: 0.12
                    x: { app.frame; return app.toX(app.clouds[index] ? app.clouds[index].x : 0) - width / 2 }
                    y: { app.frame; return app.toY(app.clouds[index] ? app.clouds[index].y : 0) }
                }
            }

            // pickups
            Repeater {
                model: 4
                Rectangle {
                    width: 8 * app.unit; height: width; radius: width / 2
                    color: { app.frame; return app.pickups[index] && app.pickups[index].kind === "double" ? "#4cc9f0" : "#06d6a0" }
                    visible: { app.frame; return index < app.pickups.length }
                    x: { app.frame; return app.toX(app.pickups[index] ? app.pickups[index].x : 0) - width / 2 }
                    y: { app.frame; return app.toY(app.pickups[index] ? app.pickups[index].y : 0) - height / 2 }
                    Text {
                        anchors.centerIn: parent
                        text: parent.color === "#4cc9f0" ? "2x" : "S"
                        color: "#0b1d3a"; font.pixelSize: 12 * app.unit / 4; font.bold: true
                    }
                }
            }

            // player bullets
            Repeater {
                model: 60
                Rectangle {
                    width: 0.9 * app.unit; height: 3.2 * app.unit; radius: width / 2
                    color: "#ffd166"
                    visible: { app.frame; return index < app.bullets.length }
                    x: { app.frame; return app.toX(app.bullets[index] ? app.bullets[index].x : 0) - width / 2 }
                    y: { app.frame; return app.toY(app.bullets[index] ? app.bullets[index].y : 0) - height / 2 }
                }
            }

            // enemy shots
            Repeater {
                model: 60
                Rectangle {
                    width: 1.8 * app.unit; height: width; radius: width / 2
                    color: "#ff595e"
                    visible: { app.frame; return index < app.shots.length }
                    x: { app.frame; return app.toX(app.shots[index] ? app.shots[index].x : 0) - width / 2 }
                    y: { app.frame; return app.toY(app.shots[index] ? app.shots[index].y : 0) - height / 2 }
                }
            }

            // enemies
            Repeater {
                model: 20
                Item {
                    id: enemyItem
                    readonly property var e: { app.frame; return app.enemies[index] }
                    width: 7.2 * app.unit; height: 6 * app.unit
                    visible: { app.frame; return index < app.enemies.length }
                    x: { app.frame; return app.toX(enemyItem.e ? enemyItem.e.x : 0) - width / 2 }
                    y: { app.frame; return app.toY(enemyItem.e ? enemyItem.e.y : 0) - height / 2 }
                    Rectangle {  // fuselage
                        anchors.centerIn: parent
                        width: parent.width * 0.32; height: parent.height
                        radius: width / 2
                        color: enemyItem.e && enemyItem.e.type === 1 ? "#f77f00" : (enemyItem.e && enemyItem.e.type === 2 ? "#7b2cbf" : "#d62828")
                    }
                    Rectangle {  // wings
                        anchors.horizontalCenter: parent.horizontalCenter
                        y: parent.height * 0.35
                        width: parent.width; height: parent.height * 0.22; radius: height / 2
                        color: Qt.lighter(enemyItem.e && enemyItem.e.type === 1 ? "#f77f00" : (enemyItem.e && enemyItem.e.type === 2 ? "#7b2cbf" : "#d62828"), 1.15)
                    }
                }
            }

            // boss
            Item {
                id: bossItem
                visible: app.boss !== null
                width: 20 * app.unit; height: 13 * app.unit
                x: { app.frame; return app.toX(app.boss ? app.boss.x : 50) - width / 2 }
                y: { app.frame; return app.toY(app.boss ? app.boss.y : -20) - height / 2 }
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width; height: parent.height * 0.5; radius: height / 2
                    color: { app.frame; return app.boss && app.boss.flash > 0 ? "#ffffff" : "#343a40" }
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width * 0.3; height: parent.height
                    radius: width / 2; color: "#adb5bd"
                }
                Rectangle {  // health bar
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: -10 * app.unit / 4
                    width: parent.width; height: 1.2 * app.unit
                    color: "#00000088"
                    Rectangle {
                        width: parent.width * (app.boss ? Math.max(0, app.boss.hp) / app.boss.maxhp : 0)
                        height: parent.height; color: "#ef476f"
                    }
                }
            }

            // explosions
            Repeater {
                model: 24
                Rectangle {
                    readonly property var bo: { app.frame; return app.booms[index] }
                    readonly property real k: bo ? bo.t / bo.dur : 1
                    width: (bo && bo.big ? 16 : 7) * app.unit * (0.5 + k)
                    height: width; radius: width / 2
                    color: bo && bo.big ? "#ffb703" : "#fb8500"
                    opacity: bo ? 1 - k : 0
                    visible: bo !== null && bo !== undefined
                    x: { app.frame; return app.toX(bo ? bo.x : 0) - width / 2 }
                    y: { app.frame; return app.toY(bo ? bo.y : 0) - height / 2 }
                }
            }

            // player
            Item {
                id: playerItem
                width: 8.5 * app.unit; height: 8.5 * app.unit
                x: { app.frame; return app.toX(app.px) - width / 2 }
                y: { app.frame; return app.toY(app.py) - height / 2 }
                visible: app.phase !== 2 || Math.floor(app.frame / 6) % 2 === 0
                opacity: app.invul > 0 && app.phase === 1 && Math.floor(app.frame / 4) % 2 === 0 ? 0.35 : 1
                Rectangle {  // fuselage
                    anchors.centerIn: parent
                    width: parent.width * 0.26; height: parent.height
                    radius: width / 2; color: "#e9ecef"
                }
                Rectangle {  // wings
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: parent.height * 0.42
                    width: parent.width; height: parent.height * 0.18; radius: height / 2
                    color: "#4cc9f0"
                }
                Rectangle {  // shield ring
                    anchors.centerIn: parent
                    width: parent.width * 1.5; height: width; radius: width / 2
                    color: "transparent"
                    border.width: Math.max(2, 0.4 * app.unit)
                    border.color: "#06d6a0"
                    visible: app.shield > 0
                }
            }
        }
    }

    // ---- banner and screens ----
    Text {
        anchors.centerIn: field
        text: app.banner
        visible: app.bannerT > 0 && app.phase === 1
        opacity: Math.min(1, app.bannerT)
        color: "white"; font.pixelSize: 38; font.bold: true
    }

    Rectangle {
        anchors.fill: field
        visible: app.phase !== 1
        color: "#cc0b1d3a"
        Column {
            anchors.centerIn: parent
            spacing: 14
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: app.phase === 2 ? "GAME OVER" : "SKY ACE"
                color: "white"; font.pixelSize: 40; font.bold: true
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: app.phase === 2
                text: "Score " + app.score + "   Wave " + app.wave
                color: "#bde0fe"; font.pixelSize: 22
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Best " + app.best
                color: "#ffd166"; font.pixelSize: 20
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                width: field.width * 0.8
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                color: "white"; font.pixelSize: 17
                text: app.phase === 2 ? "Tap the screen or press Space to fly again."
                                      : "Drag to fly. Shooting is automatic.\nTap to start."
            }
        }
    }
}
