"use strict";

const byId = id => document.getElementById(id);
const version = new URL(document.currentScript.src).search;
const canvas = byId("canvas");
const menu = byId("menu");
const cursor = byId("cursor");
const keys = new Set();
const MENU = 1, TYPING = 2, CAN_PAUSE = 4; // pr_state
let game, mode = "loading", started = false, recapture = false;
let x = 0, y = 0, last = 0, dirty = true;
const locked = () => document.pointerLockElement === canvas;
const active = () => mode === "playing" || mode === "controls";
const aspect = () => canvas.width / canvas.height;

function showMenu() {
    mode = started ? "paused" : "title";
    keys.clear();
    menu.hidden = false;
    cursor.hidden = byId("unlocked").hidden = byId("confirm").hidden = true;
    if (locked()) document.exitPointerLock();
    byId("actions").hidden = false;
    byId("restart").hidden = !started;
    byId("play").querySelector("span").textContent = started ? "Resume" : "Play";
    byId("status").textContent = started
        ? "Paused. Your changes are still here."
        : "Ride the trains, throw a switch, or rebuild the railway.";
    dirty = true;
}

function fail(message) {
    mode = "error";
    console.error(message);
    if (locked()) document.exitPointerLock();
    menu.hidden = false;
    cursor.hidden = byId("unlocked").hidden = byId("actions").hidden = byId("confirm").hidden = true;
    byId("status").textContent = message;
    byId("retry").hidden = false;
}

function press(key, event = {}) {
    const before = game._pr_state();
    game.ccall("pr_press", null, ["string", "number", "number"],
        [key, +(event.ctrlKey || event.metaKey || false), +!!event.shiftKey]);
    const after = game._pr_state();
    if ((before ^ after) & MENU) {
        keys.clear();
        x = innerWidth / 2;
        y = innerHeight / 2;
        if (mode === "controls" && !(after & MENU)) showMenu();
    }
    dirty = true;
}

function play() {
    mode = "playing";
    started = menu.hidden = true;
    recapture = false;
    dirty = true;
    last = 0;
    canvas.focus();
    // Some embedded browsers prohibit pointer lock. Relative movement still
    // works there while the pointer is over the canvas.
    byId("unlocked").textContent = "Move the mouse to look · Esc to pause";
    byId("unlocked").hidden = false;
    try {
        canvas.requestPointerLock?.()?.catch(() => {});
    } catch { /* Use the unlocked mouse. */ }
}

function escape() {
    if (!(game._pr_state() & CAN_PAUSE)) press("escape");
    else showMenu();
}

document.addEventListener("pointerlockchange", () => {
    dirty = true;
    if (locked()) {
        byId("unlocked").hidden = true;
        if (mode !== "playing") document.exitPointerLock();
    } else if (mode === "playing") {
        // Escape is reserved by the browser while pointer lock is active.
        // Cancel an operation first, returning mouse control on the next click.
        keys.clear();
        escape();
        if (mode === "playing") {
            recapture = true;
            byId("unlocked").textContent = "Click to capture mouse · Esc to pause";
            byId("unlocked").hidden = false;
        }
    }
});
window.addEventListener("blur", () => {
    keys.clear();
    if (mode === "playing") showMenu();
});
document.addEventListener("visibilitychange", () => {
    if (document.hidden && mode === "playing") showMenu();
    last = 0;
});

byId("play").onclick = play;
byId("help").onclick = () => {
    if (game._pr_state() & MENU) press("escape");
    mode = "controls";
    menu.hidden = true;
    canvas.focus();
    press("h");
};
byId("restart").onclick = () => {
    mode = "confirm";
    byId("actions").hidden = true;
    byId("confirm").hidden = false;
    byId("status").textContent = "Reset Grand Tour? This removes all your changes.";
    byId("cancel").focus();
};
byId("cancel").onclick = showMenu;
byId("reset").onclick = byId("retry").onclick = () => location.reload();
byId("fullscreen").hidden = !document.fullscreenEnabled;
byId("fullscreen").onclick = async () => {
    if (document.fullscreenElement) await document.exitFullscreen();
    else await document.documentElement.requestFullscreen();
};

const names = {
    BracketLeft: "leftbracket", BracketRight: "rightbracket", Minus: "minus", Equal: "plus",
    NumpadAdd: "plus", NumpadSubtract: "minus", NumpadEnter: "enter", Enter: "enter",
    ArrowUp: "up", ArrowDown: "down", ArrowLeft: "left", ArrowRight: "right",
    Backspace: "backspace", Delete: "delete", Space: "space", Tab: "tab",
    PageUp: "pageup", PageDown: "pagedown", Home: "home", End: "end",
};
window.addEventListener("keydown", event => {
    if (!active()) {
        if (event.code === "Escape" && mode === "confirm") showMenu();
        if (event.code === "Enter" && !event.repeat && (mode === "title" || mode === "paused")
            && !event.target.closest("a, button")) play();
        return;
    }
    const code = event.code;
    if (code === "Escape") {
        if (event.repeat) return;
        if (locked()) document.exitPointerLock();
        else escape();
        return;
    }
    const key = names[code] || (/^(Key[A-Z]|Digit[0-9]|Numpad[0-9])$/.test(code)
        ? code.slice(-1).toLowerCase() : "");
    if (key || code === "F5" || code === "F9" || code.startsWith("Alt")) event.preventDefault();
    keys.add(code);
    if (!key || (event.repeat && !(game._pr_state() & TYPING))) return;
    press(key, event);
});
window.addEventListener("keyup", event => keys.delete(event.code));
function pointer(click) {
    game._pr_pointer(x / innerWidth, y / innerHeight, aspect(), +click);
    if (mode === "controls" && !(game._pr_state() & MENU)) showMenu();
    dirty = true;
}
canvas.addEventListener("mousemove", event => {
    if (!active()) return;
    if (game._pr_state() & MENU) {
        x = locked() ? Math.max(0, Math.min(innerWidth, x + event.movementX)) : event.clientX;
        y = locked() ? Math.max(0, Math.min(innerHeight, y + event.movementY)) : event.clientY;
        pointer(false);
    } else if (!recapture) {
        const rate = event.shiftKey ? .045 : .115;
        game._pr_look(rate * event.movementX, -rate * event.movementY);
        byId("unlocked").hidden = true;
    }
});
canvas.addEventListener("mousedown", event => {
    if (!active()) return;
    event.preventDefault();
    if (recapture && mode === "playing" && !(game._pr_state() & MENU)) return play();
    if (event.button === 0 && (game._pr_state() & MENU)) {
        if (!locked()) { x = event.clientX; y = event.clientY; }
        pointer(true);
    } else if (event.button === 0 || event.button === 2) {
        press(event.button === 0 ? "lmb" : "rmb", event);
    }
    if (mode === "playing" && !locked() && !(game._pr_state() & MENU)) play();
});
canvas.addEventListener("wheel", event => {
    if (!active() || !event.deltaY) return;
    event.preventDefault();
    press(event.deltaY < 0 ? "wheelup" : "wheeldown", event);
}, {passive: false});
canvas.addEventListener("contextmenu", event => event.preventDefault());
canvas.addEventListener("webglcontextlost", () => fail("Graphics connection lost. Reload to restart the tour."));
window.addEventListener("resize", () => { dirty = true; });

function draw(time) {
    if (mode === "error") return;
    const dt = last ? Math.min(.1, (time - last) / 1000) : 0;
    const moving = mode === "playing" && !(game._pr_state() & MENU);
    const idleTour = mode === "title" && (!last || time - last >= 1000 / 24);
    if (!document.hidden && (dirty || moving || idleTour)) {
        dirty = false;
        last = time;
        const scale = Math.min(devicePixelRatio, 3840 / innerWidth, 2160 / innerHeight);
        const width = Math.max(1, Math.round(innerWidth * scale));
        const height = Math.max(1, Math.round(innerHeight * scale));
        if (canvas.width !== width || canvas.height !== height) {
            canvas.width = width;
            canvas.height = height;
        }
        cursor.hidden = !active() || !locked() || !(game._pr_state() & MENU);
        if (!cursor.hidden) cursor.style.transform = 'translate(' + x + 'px,' + y + 'px)';
        const held = code => +keys.has(code);
        const ctrl = held("ControlLeft") || held("ControlRight") || held("MetaLeft") || held("MetaRight");
        try {
            game._pr_draw(moving || idleTour ? dt : 0, width, height,
                held("KeyW") - held("KeyS"), (!ctrl && held("KeyD")) - held("KeyA"),
                held("Space") - (!ctrl && held("KeyC")), held("AltLeft") || held("AltRight"),
                held("ShiftLeft") || held("ShiftRight"), +active());
        } catch (error) {
            console.error(error);
            fail("The renderer stopped. Reload to restart the tour.");
            return;
        }
    }
    requestAnimationFrame(draw);
}

async function start() {
    const [instance, response] = await Promise.all([
        createPlayroom({canvas, locateFile: filename => filename + version}),
        fetch("GrandTourWeb.bin" + version),
    ]);
    if (!response.ok) throw new Error("Layout HTTP " + response.status);
    game = instance;
    const layout = new Uint8Array(await response.arrayBuffer());
    if (!layout.length || layout.length > 2 ** 20) throw new Error("Invalid tour size");
    const error = game.ccall("pr_start", "string", ["array", "number"], [layout, layout.length]);
    if (error) return fail(error);
    showMenu();
    requestAnimationFrame(draw);
}
start().catch(error => {
    console.error(error);
    fail("Couldn’t open Grand Tour. Check your connection and WebGL 2 support.");
});
