// Optional browser integration test. Run against a staged or published build.
const assert = require("node:assert/strict");
const {chromium} = require("playwright");

async function check(browser) {
    const page = await browser.newPage({viewport: {width: 1320, height: 780}});
    page.setDefaultTimeout(15000);
    const errors = [];
    page.on("pageerror", error => errors.push(error.message));
    page.on("console", message => {
        if (message.type() === "error") errors.push(message.text());
    });
    page.on("request", request => {
        // The public host adds a Cloudflare page-performance beacon.
        const url = new URL(request.url());
        if (request.method() === "POST" && url.origin === "https://castled.codes" &&
            url.pathname === "/cdn-cgi/rum") return;
        if (!["GET", "HEAD"].includes(request.method())) errors.push(request.method() + " " + request.url());
    });
    // Observe the HUD's actual rasterized labels without exposing a test API in the game.
    await page.addInitScript(() => {
        window.labels = [];
        const text = CanvasRenderingContext2D.prototype.fillText;
        CanvasRenderingContext2D.prototype.fillText = function (label, ...args) {
            window.labels.push(label);
            return text.call(this, label, ...args);
        };
    });
    const waitLabel = text => page.waitForFunction(s => window.labels.some(t => t.includes(s)), text);
    const key = name => page.keyboard.press(name);
    const waitState = bits => page.waitForFunction(b => game._pr_state() === b, bits);
    const checkStorage = async () => {
        const usage = await page.evaluate(async () => [
            localStorage.length, sessionStorage.length, (await indexedDB.databases()).length
        ]);
        assert.deepEqual(usage, [0, 0, 0]);
    };

    await page.goto(process.argv[2] || "http://127.0.0.1:8251/playroom/");
    // A throttled GitHub API must never leave the menu with dead downloads.
    const api = "https://api.github.com/repos/castledking/Playroom/releases/latest";
    await page.context().route(api, route => route.fulfill({status: 403, body: "rate limited"}));
    const [downloads] = await Promise.all([page.waitForEvent("popup"), page.locator("#downloads").click()]);
    const files = downloads.locator("a[data-asset]");
    await files.first().waitFor();
    const packages = await files.evaluateAll(nodes => nodes.map(a => [a.dataset.asset, a.href]));
    const version = await downloads.locator("#version").textContent();
    assert.equal(new Set(packages.map(([name]) => name)).size, 4);
    for (const [name, url] of packages) {
        assert.equal(url, "https://github.com/castledking/Playroom/releases/download/" + version + "/" + name);
    }
    assert.equal(await downloads.locator(".play").evaluate(a => a.href), page.url());
    await downloads.close();
    await page.context().unroute(api);
    await page.bringToFront();
    await page.locator("#help").click();
    await waitLabel("Pause or cancel");
    assert.equal(await page.evaluate(() => labels.some(t => /F5|F9|Save or load/.test(t))), false);
    await key("Escape");
    await page.locator("#play").click();
    await page.waitForFunction(() => document.pointerLockElement === canvas);
    await waitLabel("Build camera");
    await waitLabel("Extra-long straight");
    await key("Delete");
    await waitLabel("Returned to storage");
    await key("Control+z");
    await waitLabel("Change undone");
    await key("Control+y");
    await waitLabel("Change restored");
    await key("Tab");
    await waitLabel("Toy catalogue");
    await page.locator("#cursor").waitFor({state: "visible"});
    await page.keyboard.type("curve");
    await waitLabel("curve");
    await key("Enter");
    await waitState(0); // Held object, no panel
    await key("r");
    await page.mouse.wheel(0, 120);
    await page.mouse.down({button: "right"});
    await page.mouse.up({button: "right"});
    await waitState(4); // Free to pause
    await key("b");
    await waitLabel("Back on foot");
    await page.keyboard.down("w");
    await page.mouse.move(250, 230);
    await page.keyboard.up("w");
    await key("h");
    await waitState(1);
    await key("h");
    await waitState(4);
    await key("Escape");
    await page.locator("#restart").click();
    await page.locator("#cancel").click();
    await checkStorage();
    assert.equal(await page.evaluate(() => canvas.getContext("webgl2").getError()), 0);
    await page.locator("#restart").click();
    await Promise.all([page.waitForEvent("load"), page.locator("#reset").click()]);
    await page.locator("#play").click();
    await waitLabel("Extra-long straight");
    await key("Control+z");
    await waitLabel("Nothing to undo");
    // Aim at the parked express on the short line beyond the city.
    await page.evaluate(() => canvas.dispatchEvent(new MouseEvent("mousemove", {
        movementX: -260, movementY: -81
    })));
    await waitLabel("Stopped");
    await key("v");
    await waitLabel("Following");
    await key("v");
    await waitLabel("In the cab");
    await key("x");
    await waitLabel("Reverse");
    await key("x");
    await waitLabel("Forward");
    await key("t");
    await waitLabel("Running");
    await key("=");
    await waitLabel("32 cm/s");
    await key("t");
    await waitLabel("Stopped  ·  32 cm/s");
    await checkStorage();
    assert.deepEqual(errors, []);
    console.log("Passed web tour, controls, edit history, catalogue, pause, reset and storage checks.");
}

(async () => {
    const browser = await chromium.launch({
        executablePath: process.env.CHROMIUM || undefined,
        args: ["--enable-gpu", "--use-angle=gl", "--enable-unsafe-swiftshader"],
    });
    try {
        await check(browser);
    } finally {
        await browser.close();
    }
})().catch(error => { console.error(error); process.exitCode = 1; });
