#!/usr/bin/env node
// Capture the XRift Studio screens used by the beginner book
// "はじめてのXRift Studio" from the live browser editor.
//
// The book builds one small world, 「空の下の小さな広場」: the floor and the box a
// new world starts with are kept and grown into a plaza under a blue sky, with a
// rabbit sign, a bench and two trees. Nothing is created and deleted.
//
// The script starts from a fresh browser profile, follows the book step by
// step (A new-project, B editor-layout, C transform-basics, G sky-light,
// D collider-spawn, E material-color, F sign, H import-assets, I finish-check,
// J publish, K beauty) and saves one full-window PNG per documented state as
// <out>/<group>/<name>.png. It also writes <out>/capture-manifest.json with the
// Studio version, the browser, and for every picture the step it belongs to
// and the device-pixel rectangle [x, y, width, height] of every element that
// step points at (plus `sceneRect`, the 3D view), so crops can be re-aligned
// when the UI moves.
//
// Usage (run it from the Studio checkout so Playwright resolves):
//
//   cd <xrift-studio checkout>
//   node <hon>/scripts/capture-studio-screens.mjs \
//     --studio <xrift-studio checkout> \
//     --url https://webxr-jp.github.io/xrift-studio/editor.html \
//     --out <output directory>
//
// Environment variables STUDIO_REPO, STUDIO_URL and CAPTURE_OUT are used when
// the matching option is missing. Other options:
//   --headed            show the browser window
//   --chromium-args "…" replace the default Chromium flags
//   CAPTURE_WALK_BURSTS / CAPTURE_WALK_MS  how many times and how long W is
//                       pressed in the first Play (default 2 × 150 ms)
//   CAPTURE_PLAY_CLICK=1  click the Play view before walking (needs --headed,
//                       headless Chromium refuses the mouse capture)
//
// Rules this script keeps:
// - Real application state only: no mocked data, no DOM edits, no injected CSS.
// - Assets come from the in-app asset store, as the book describes.
// - It never signs in, never types an API key and never presses an upload or
//   publish button. The publish dialog is photographed with the key field empty,
//   and the export dialog is photographed without pressing 「ダウンロード」.

import { createRequire } from "node:module";
import { mkdirSync, writeFileSync } from "node:fs";
import path from "node:path";
import process from "node:process";

// ---------------------------------------------------------------------------
// Options
// ---------------------------------------------------------------------------

function readOptions(argv) {
  const options = {
    studio: process.env.STUDIO_REPO ?? process.cwd(),
    url: process.env.STUDIO_URL ?? "https://webxr-jp.github.io/xrift-studio/editor.html",
    out: process.env.CAPTURE_OUT ?? path.resolve("studio-captures"),
    headed: false,
    // WebGL has to render for real. On macOS the Metal ANGLE backend works in
    // headless Chromium; elsewhere let Chromium pick (SwiftShader is allowed).
    chromiumArgs:
      process.platform === "darwin"
        ? ["--use-angle=metal", "--ignore-gpu-blocklist"]
        : ["--ignore-gpu-blocklist", "--enable-unsafe-swiftshader"],
  };
  for (let i = 0; i < argv.length; i += 1) {
    const arg = argv[i];
    if (arg === "--studio") options.studio = argv[++i];
    else if (arg === "--url") options.url = argv[++i];
    else if (arg === "--out") options.out = argv[++i];
    else if (arg === "--headed") options.headed = true;
    else if (arg === "--chromium-args") options.chromiumArgs = argv[++i].split(/\s+/).filter(Boolean);
    else throw new Error(`Unknown option: ${arg}`);
  }
  options.studio = path.resolve(options.studio);
  options.out = path.resolve(options.out);
  return options;
}

const options = readOptions(process.argv.slice(2));
const requireFromStudio = createRequire(path.join(options.studio, "package.json"));
const { chromium } = requireFromStudio("@playwright/test");

// Values the book tells the reader to type. Keep them in one place so a
// manuscript change is a one-line change here.
const BOOK = {
  projectName: "my-first-world",
  // C: the starting Box becomes the base of the sign, the floor gets wide.
  box: { position: [-2.5, 0.5, -3], scale: [1.4, 1, 0.6], rotationTrialY: 45, color: "#c9a27a" },
  floor: { scale: [20, 20, 1], color: "#8fb573" },
  // G: a daytime sky, and the Light turned so that it shines from above and
  // from the starting side. Its colour and strength stay as they are.
  sky: { pack: "一日の空・7つの時間帯", name: "昼の青空" },
  light: { rotation: [-10, 20, 0] },
  // D: the player starts here and looks towards -Z (rotation 0). From Z 4 the
  // whole plaza fits in the Play view.
  spawn: { position: [0, 0.1, 4], rotation: [0, 0, 0] },
  // F: a Plane with a rabbit picture, standing on the Box. It stays at the top
  // level of the Hierarchy.
  sign: { name: "看板", image: "うさぎ", position: [-2.5, 1.7, -3], rotation: [0, 0, 0], scale: [1.4, 1.4, 1] },
  // H
  bench: { search: "ベンチ", card: "ベンチ", position: [0, 0, -7] },
  tree: { search: "木", card: "木", left: "木（左）", right: "木（右）", leftPosition: [-2.5, 0, -9], rightPosition: [2.5, 0, -9] },
  // J
  worldTitle: "空の下の小さな広場",
  worldDescription: "空の下で、看板とベンチと木のある小さな広場です。",
};

const DEVICE_SCALE_FACTOR = 1.5;
const VIEWPORT = { width: 1600, height: 1100 };
const PORTRAIT_VIEWPORT = { width: 1100, height: 1556 };

// ---------------------------------------------------------------------------
// Studio version
// ---------------------------------------------------------------------------

// The editor does not show its version. The landing page that is deployed
// together with the editor carries a build-time snapshot of the latest GitHub
// release (`tag_name`), so read it from that bundle and keep the deployment
// time of editor.html next to it.
async function detectStudioVersion(editorUrl) {
  const result = { version: null, method: null, editorLastModified: null, landingBundle: null, localCheckout: null };
  try {
    const head = await fetch(editorUrl, { method: "HEAD" });
    result.editorLastModified = head.headers.get("last-modified");
    const landingUrl = new URL("./", editorUrl);
    const html = await (await fetch(landingUrl)).text();
    const scripts = [...html.matchAll(/(?:src|href)="([^"]+\.js)"/g)].map((match) => new URL(match[1], landingUrl).href);
    for (const script of scripts) {
      const source = await (await fetch(script)).text();
      const tag = source.match(/tag_name:\s*[`"'](v?\d+\.\d+\.\d+)[`"']/);
      if (tag) {
        result.version = tag[1].replace(/^v/, "");
        result.landingBundle = script;
        result.method =
          "release snapshot (tag_name) baked into the landing-page bundle deployed with the editor; the editor UI shows no version";
        break;
      }
    }
  } catch (error) {
    result.method = `version lookup failed: ${error.message}`;
  }
  try {
    result.localCheckout = requireFromStudio("./package.json").version;
  } catch {
    // The checkout is only used to resolve Playwright; its version is optional.
  }
  return result;
}

// ---------------------------------------------------------------------------
// Browser and small helpers
// ---------------------------------------------------------------------------

const startedAt = Date.now();
const studio = await detectStudioVersion(options.url);
const manifest = {
  studioUrl: options.url,
  studioVersion: studio.version,
  studio,
  capturedAt: new Date().toISOString(),
  viewport: {
    width: VIEWPORT.width,
    height: VIEWPORT.height,
    deviceScaleFactor: DEVICE_SCALE_FACTOR,
    pixels: [VIEWPORT.width * DEVICE_SCALE_FACTOR, VIEWPORT.height * DEVICE_SCALE_FACTOR],
  },
  rectangles: "targets and sceneRect are [x, y, width, height] in pixels of the saved PNG",
  method:
    "Playwright Chromium, fresh browser context, live browser editor. Real application state; assets from the in-app asset store; no sign-in, no API key, no upload.",
  book: BOOK,
  browser: null,
  captures: [],
  observations: {},
  durationSeconds: null,
};
console.log(`Studio ${manifest.studioVersion ?? "(unknown version)"} at ${options.url}`);

const browser = await chromium.launch({ headless: !options.headed, args: options.chromiumArgs });
// A new context is a new profile: no saved projects, no account, no history.
const context = await browser.newContext({
  viewport: VIEWPORT,
  deviceScaleFactor: DEVICE_SCALE_FACTOR,
  locale: "ja-JP",
  timezoneId: "Asia/Tokyo",
});
const page = await context.newPage();
page.on("pageerror", (error) => console.log(`  [pageerror] ${String(error).slice(0, 200)}`));

const settle = (ms = 600) => page.waitForTimeout(ms);
const escapeRegExp = (text) => text.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
const undoKey = process.platform === "darwin" ? "Meta+z" : "Control+z";

const banner = () => page.getByRole("banner");
const hierarchyPanel = () => page.getByRole("complementary", { name: "Hierarchy" });
const hierarchy = () => page.getByRole("tree", { name: "シーンのEntity階層" });
const inspector = () => page.getByRole("complementary", { name: "Inspector" });
const assetsPanel = () => page.getByRole("region", { name: "Assets" });
// The scene region is renamed "Play Window" while Play is running.
const sceneView = () => page.getByRole("region", { name: /^(シーン|Play Window)$/ });
const sceneCanvas = () => sceneView().locator("canvas").first();
const statusBarText = async () =>
  (await page.getByRole("contentinfo").getByRole("status").innerText().catch(() => "")).trim();
const gear = () => page.getByRole("button", { name: /^シーン設定を(開く|閉じる)$/ });

/** The Hierarchy row button of an Entity. `nth` picks among equal names. */
const entityRow = (name, nth = 0) =>
  hierarchy().getByRole("button", { name: new RegExp(`^${escapeRegExp(name)}、`) }).nth(nth);
/** The whole Hierarchy line of an Entity (name, eye and delete buttons). */
const entityLine = (name, nth = 0) => entityRow(name, nth).locator("xpath=ancestor::*[@role='treeitem'][1]");

/** One X/Y/Z box of a Transform row ("位置" | "回転" | "大きさ"), label included. */
const vectorField = (group, axis) =>
  inspector().getByRole("spinbutton", { name: `${group} ${axis}`, exact: true }).locator("xpath=..");
const vectorRow = (group) => [vectorField(group, "X"), vectorField(group, "Z")];
const transformRows = () => [vectorField("位置", "X"), vectorField("大きさ", "Z")];

async function setNumber(name, value) {
  const field = inspector().getByRole("spinbutton", { name, exact: true });
  await field.fill(String(value));
  await field.press("Enter"); // the book: "数値は入力後にEnterで確定します"
}

/** Type a Transform row. `null` leaves an axis as it is. */
async function setVector(group, values) {
  const axes = ["X", "Y", "Z"];
  for (let i = 0; i < 3; i += 1) {
    if (values[i] === null || values[i] === undefined) continue;
    await setNumber(`${group} ${axes[i]}`, values[i]);
  }
}

async function readTransform() {
  const read = async (group) =>
    Promise.all(["X", "Y", "Z"].map((axis) => inspector().getByRole("spinbutton", { name: `${group} ${axis}`, exact: true }).inputValue()));
  return { position: await read("位置"), rotation: await read("回転"), scale: await read("大きさ") };
}

const entityNameField = () => inspector().getByRole("textbox", { name: "Entity名" });

/** Select an Entity in the Hierarchy and make sure the Inspector shows it. */
async function selectEntity(name, nth = 0) {
  await entityRow(name, nth).click();
  await settle(300);
  await inspector().getByRole("heading", { name: "Transform" }).scrollIntoViewIfNeeded().catch(() => {});
  await entityNameField().scrollIntoViewIfNeeded();
  const shown = await entityNameField().inputValue();
  if (shown !== name) throw new Error(`Expected the Inspector to show ${name}, it shows ${shown}`);
}

async function renameSelectedEntity(name) {
  await entityNameField().fill(name);
  await entityNameField().press("Enter");
  await settle(300);
}

async function waitUntilSaved() {
  await banner().getByRole("status").filter({ hasText: "保存済み" }).waitFor({ timeout: 30_000 });
}

async function openHierarchyMenu(name, nth = 0) {
  await entityRow(name, nth).click({ button: "right" });
  const menu = page.getByRole("menu", { name: "Hierarchyの編集" });
  await menu.waitFor();
  await settle(300);
  return menu;
}

/** 「素材を追加」 in the top bar. */
async function openAddMenu() {
  await banner().getByRole("button", { name: "素材を追加", exact: true }).click();
  const menu = page.getByRole("menu", { name: "素材を追加", exact: true });
  await menu.waitFor();
  return menu;
}

const store = () => page.getByRole("dialog", { name: "アセットストア" });
const storeCategory = (category) =>
  store()
    .getByRole("navigation", { name: "素材と機能" })
    .getByRole("button", { name: new RegExp(`^${escapeRegExp(category)}`) });

/** 「素材を追加」→「アセットストア」, then a category in the left column. */
async function openStore(category) {
  if (!(await store().count())) {
    const menu = await openAddMenu();
    await menu.getByRole("menuitem", { name: "アセットストア" }).click();
    await store().waitFor();
  }
  await storeCategory(category).click();
  await settle(1200);
}

async function closeStore() {
  if (await store().count()) {
    await store().getByRole("button", { name: "「アセットストア」を閉じる" }).click();
    await store().waitFor({ state: "detached" });
  }
}

/** A card of a store list (region name) whose title is exactly `title`. */
const listCard = (region, title) =>
  store()
    .getByRole("region", { name: region })
    .getByRole("button")
    .filter({ has: page.getByRole("paragraph").filter({ hasText: new RegExp(`^${escapeRegExp(title)}$`) }) });
const listTitles = (region) =>
  store()
    .getByRole("region", { name: region })
    .getByRole("button")
    .evaluateAll((cards) => cards.map((card) => (card.querySelector("p")?.textContent ?? "").trim()).filter(Boolean));

/** Store thumbnails are drawn lazily; wait for the one that will be shown. */
async function waitForThumbnail(card) {
  await card.getByText("表示待ち").waitFor({ state: "detached", timeout: 30_000 }).catch(() => {});
}

/** An asset card in the Assets panel. The card's name is in its title attribute. */

async function openSceneSettings() {
  if ((await gear().getAttribute("aria-pressed")) !== "true") await gear().click();
  await inspector().getByRole("heading", { name: "公開情報" }).waitFor();
  await settle(400);
}

async function closeSceneSettings() {
  if ((await gear().getAttribute("aria-pressed")) === "true") await gear().click();
  await settle(400);
}

function observe(key, value) {
  manifest.observations[key] = value;
  console.log(`  [observed] ${key}: ${JSON.stringify(value)}`);
}

// ---------------------------------------------------------------------------
// Looking at pixels
// ---------------------------------------------------------------------------

// Screenshots are compared in a blank helper tab so the script needs no image
// library. The editor page itself is never touched.
let helperPage = null;
async function analyse(kind, payload) {
  if (!helperPage) {
    helperPage = await context.newPage();
    await helperPage.goto("about:blank");
    await page.bringToFront();
  }
  return helperPage.evaluate(
    async ({ kind, payload }) => {
      const decode = async (b64) => {
        const blob = await (await fetch(`data:image/png;base64,${b64}`)).blob();
        const bitmap = await createImageBitmap(blob);
        const canvas = new OffscreenCanvas(bitmap.width, bitmap.height);
        const context2d = canvas.getContext("2d", { willReadFrequently: true });
        context2d.drawImage(bitmap, 0, 0);
        return context2d.getImageData(0, 0, bitmap.width, bitmap.height);
      };
      const boxOf = (width, height, matches, minRun = 2) => {
        const columns = new Uint32Array(width);
        const rows = new Uint32Array(height);
        let count = 0;
        let sumX = 0;
        let sumY = 0;
        for (let y = 0; y < height; y += 1) {
          for (let x = 0; x < width; x += 1) {
            if (!matches((y * width + x) * 4, x, y)) continue;
            columns[x] += 1;
            rows[y] += 1;
            count += 1;
            sumX += x;
            sumY += y;
          }
        }
        let x0 = -1;
        let x1 = -1;
        let y0 = -1;
        let y1 = -1;
        for (let x = 0; x < width; x += 1) if (columns[x] >= minRun) { if (x0 < 0) x0 = x; x1 = x; }
        for (let y = 0; y < height; y += 1) if (rows[y] >= minRun) { if (y0 < 0) y0 = y; y1 = y; }
        return {
          count,
          box: x0 < 0 || y0 < 0 ? null : [x0, y0, x1 - x0 + 1, y1 - y0 + 1],
          centroid: count ? [sumX / count, sumY / count] : null,
          size: [width, height],
        };
      };
      if (kind === "diff") {
        const a = await decode(payload.a);
        const b = await decode(payload.b);
        const threshold = payload.threshold ?? 24;
        return boxOf(a.width, a.height, (i) =>
          Math.abs(a.data[i] - b.data[i]) > threshold ||
          Math.abs(a.data[i + 1] - b.data[i + 1]) > threshold ||
          Math.abs(a.data[i + 2] - b.data[i + 2]) > threshold,
        );
      }
      if (kind === "range") {
        const a = await decode(payload.a);
        const [r0, g0, b0] = payload.min;
        const [r1, g1, b1] = payload.max;
        const [left, top, right, bottom] = payload.region ?? [0, 0, 1, 1];
        return boxOf(a.width, a.height, (i, x, y) =>
          x >= left * a.width && x <= right * a.width && y >= top * a.height && y <= bottom * a.height &&
          a.data[i] >= r0 && a.data[i] <= r1 && a.data[i + 1] >= g0 && a.data[i + 1] <= g1 && a.data[i + 2] >= b0 && a.data[i + 2] <= b1,
        );
      }
      return null;
    },
    { kind, payload },
  );
}

/** The 3D view as a CSS-pixel screenshot. */
async function canvasShot() {
  const box = await sceneCanvas().boundingBox();
  const buffer = await page.screenshot({ clip: box, scale: "css" });
  return { b64: buffer.toString("base64"), box };
}

/**
 * Where an Entity is drawn in the 3D view, as a CSS-pixel page rectangle.
 * The Entity is hidden with its eye button in the Hierarchy, the two pictures
 * are compared, and the eye is switched on again. The rectangle includes the
 * shadow and the selection outline. Returns null when nothing changes.
 */
async function entitySceneRect(name) {
  const eye = hierarchy().getByRole("button", { name: new RegExp(`^${escapeRegExp(name)}を(有効|無効)にする$`) }).first();
  const shown = await canvasShot();
  await eye.click();
  await settle(700);
  const hidden = await canvasShot();
  await eye.click();
  await settle(700);
  const difference = await analyse("diff", { a: shown.b64, b: hidden.b64 });
  if (!difference.box) return null;
  return { rect: [difference.box[0] + shown.box.x, difference.box[1] + shown.box.y, difference.box[2], difference.box[3]] };
}

/** The red and green arrows of the move gizmo (approximate page rectangle). */
async function gizmoParts() {
  const shot = await canvasShot();
  const red = await analyse("range", { a: shot.b64, min: [200, 30, 50], max: [255, 110, 140] });
  const green = await analyse("range", { a: shot.b64, min: [20, 170, 50], max: [110, 255, 140] });
  const toPage = (box) => (box ? [box[0] + shot.box.x, box[1] + shot.box.y, box[2], box[3]] : null);
  return { red, green, redRect: toPage(red.box), greenRect: toPage(green.box), canvas: shot.box };
}

function unionRects(...rects) {
  const list = rects.filter(Boolean);
  if (!list.length) return null;
  const x0 = Math.min(...list.map((r) => r[0]));
  const y0 = Math.min(...list.map((r) => r[1]));
  const x1 = Math.max(...list.map((r) => r[0] + r[2]));
  const y1 = Math.max(...list.map((r) => r[1] + r[3]));
  return { rect: [x0, y0, x1 - x0, y1 - y0] };
}

// ---------------------------------------------------------------------------
// The editing camera
// ---------------------------------------------------------------------------

// The scene view is an orbit camera: left-drag turns it around its target,
// right-drag slides the target, the wheel changes the distance. The drags start
// in the upper part of the view, away from the objects and the gizmo.
async function sceneDrag(dx, dy, button = "left") {
  const box = await sceneCanvas().boundingBox();
  const x = box.x + box.width / 2;
  const y = box.y + Math.min(120, box.height * 0.16); // sky or empty space: a drag that starts on an object would move it
  await page.mouse.move(x, y);
  await page.mouse.down({ button });
  await page.mouse.move(x + dx, y + dy, { steps: 16 });
  await page.mouse.up({ button });
  if (button === "right") {
    // Letting go of the right button also opens the scene's context menu.
    await settle(300);
    await page.keyboard.press("Escape");
  }
  await settle(1300); // the camera eases out
}

/** Turn the camera: positive azimuth moves it towards -X, positive elevation lifts it. */
async function orbit(azimuthDegrees, elevationDegrees) {
  const { height } = await sceneCanvas().boundingBox();
  if (azimuthDegrees) await sceneDrag((azimuthDegrees * height) / 360, 0);
  if (elevationDegrees) await sceneDrag(0, (elevationDegrees * height) / 360);
}

async function zoomOut(steps) {
  const box = await sceneCanvas().boundingBox();
  const x = box.x + box.width / 2;
  const y = box.y + Math.min(120, box.height * 0.16);
  for (let i = 0; i < Math.abs(steps); i += 1) {
    await page.mouse.move(x + (i % 2), y); // the wheel goes to whatever is under the pointer
    await page.mouse.wheel(0, steps > 0 ? 300 : -300); // about 5% per step
    await settle(450);
  }
  await settle(900);
}

/** Camera position as the 「診断」 panel shows it. */
async function readCamera() {
  const button = sceneView().getByRole("button", { name: "シーン診断表示" });
  const wasOpen = (await button.getAttribute("aria-pressed")) === "true";
  if (!wasOpen) await button.click();
  let text = null;
  for (let attempt = 0; attempt < 10 && !text; attempt += 1) {
    await settle(400);
    text = (await sceneView().innerText()).match(/Camera ([^\n·]*)/)?.[1]?.trim() ?? null;
  }
  if (!wasOpen) await button.click();
  await settle(300);
  return text;
}

/**
 * The wide view used from step C4 on: from the starting camera (7, 5, 7 looking at
 * the origin) the target is moved 5 m towards -Z, the camera is lowered to
 * about 8° and turned 20° to the right, then pulled back a little.
 */
async function plazaCamera() {
  const { height } = await sceneCanvas().boundingBox();
  await orbit(45, 0); // onto the +Z axis
  await orbit(0, 72); // straight down (stops at the top)
  await sceneDrag(0, (407 * height) / 747, "right"); // target to Z = -5
  await orbit(0, -82);
  await orbit(-20, 0);
  await zoomOut(1);
  observe("plazaCamera", await readCamera());
}

// ---------------------------------------------------------------------------
// Capturing
// ---------------------------------------------------------------------------

async function unionBox(target) {
  if (target && !Array.isArray(target) && Array.isArray(target.rect)) {
    const [x, y, width, height] = target.rect;
    return { x0: x, y0: y, x1: x + width, y1: y + height };
  }
  const locators = Array.isArray(target) ? target : [target];
  let union = null;
  for (const locator of locators) {
    if (!locator) continue;
    // A target that is missing is recorded as null instead of stopping the run.
    const box = await locator.first().boundingBox({ timeout: 3000 }).catch(() => null);
    if (!box) continue;
    if (!union) union = { x0: box.x, y0: box.y, x1: box.x + box.width, y1: box.y + box.height };
    else {
      union.x0 = Math.min(union.x0, box.x);
      union.y0 = Math.min(union.y0, box.y);
      union.x1 = Math.max(union.x1, box.x + box.width);
      union.y1 = Math.max(union.y1, box.y + box.height);
    }
  }
  return union;
}

const toPixels = (box) =>
  box ? [box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0].map((value) => Math.round(value * DEVICE_SCALE_FACTOR * 100) / 100) : null;

/**
 * Save <out>/<group>/<name>.png (the whole window).
 *
 * `targets` maps a label to what the step points at: a locator, a list of
 * locators (their union) or `{ rect: [x, y, width, height] }` in CSS pixels
 * (used for things inside the 3D view). They are stored in pixels of the PNG.
 */
async function capture(group, name, step, shows, targets = {}, { wait = 700 } = {}) {
  await settle(wait);
  const file = path.join(options.out, group, `${name}.png`);
  mkdirSync(path.dirname(file), { recursive: true });
  await page.screenshot({ path: file });
  const recorded = {};
  for (const [label, target] of Object.entries(targets)) recorded[label] = target ? toPixels(await unionBox(target)) : null;
  const viewport = page.viewportSize();
  manifest.captures.push({
    file: path.relative(options.out, file),
    group,
    name,
    step,
    shows,
    viewport: [viewport.width, viewport.height],
    pixels: [viewport.width * DEVICE_SCALE_FACTOR, viewport.height * DEVICE_SCALE_FACTOR],
    statusBar: await statusBarText(),
    sceneRect: toPixels(await unionBox(sceneCanvas())),
    targets: recorded,
  });
  console.log(`  captured ${group}/${name}.png`);
  return file;
}

// ---------------------------------------------------------------------------
// Play
// ---------------------------------------------------------------------------

const playButton = () => sceneView().getByRole("button", { name: /^Play/ });
const stopButton = () => sceneView().getByRole("button", { name: /^Stop/ });
const playHint = () => sceneView().getByRole("status").first();

async function startPlay() {
  await playButton().click();
  await page.getByRole("region", { name: "Play Window" }).waitFor();
  await settle(6500); // physics world, models and sky need a few frames
}

async function stopPlay() {
  await page.keyboard.press("Escape"); // the book: "Escでマウスを解放し"
  await settle(500);
  await stopButton().click();
  await page.getByRole("region", { name: "シーン", exact: true }).waitFor();
  await settle(1500);
}

/** Drag inside the Play view: turns the player's view while the mouse is not captured. */
async function playDrag(dx, dy) {
  const box = await sceneCanvas().boundingBox();
  const x = box.x + box.width / 2;
  const y = box.y + box.height * 0.42;
  await page.mouse.move(x, y);
  await page.mouse.down();
  await page.mouse.move(x + dx, y + dy, { steps: 10 });
  await page.mouse.up();
  await settle(500);
}

async function walk(key, milliseconds) {
  await page.keyboard.down(key);
  await settle(milliseconds);
  await page.keyboard.up(key);
  await settle(700);
}

// ---------------------------------------------------------------------------
// The book, page by page
// ---------------------------------------------------------------------------

/** A 「制作を始める」: project list, the two creation dialogs, the editor. */
async function pageNewProject() {
  console.log("A new-project");
  await page.goto(options.url, { waitUntil: "networkidle" });
  const create = page.getByRole("button", { name: /新規プロジェクト/ });
  await create.waitFor();
  await capture("new-project", "project-library", "A1", "プロジェクト一覧と「新規プロジェクト」", { 新規プロジェクト: create }, { wait: 1500 });

  await create.click();
  const world = page.getByRole("button", { name: /ワールドを作る/ });
  await world.waitFor();
  observe("createChoices", await page.getByRole("button", { name: /を作る/ }).allInnerTexts());
  await capture("new-project", "create-choice", "A2", "「新規プロジェクト」の選択肢。「ワールドを作る」を選ぶ", {
    ワールドを作る: world,
    アイテムを作る: page.getByRole("button", { name: /アイテムを作る/ }),
  });

  await world.click();
  const name = page.getByRole("textbox", { name: "プロジェクト名" });
  await name.fill(BOOK.projectName);
  const open = page.getByRole("button", { name: "作成して開く" });
  await capture("new-project", "create-name", "A3", "「新しいワールド」。プロジェクト名と「作成して開く」", { プロジェクト名: name, 作成して開く: open });

  await open.click();
  await hierarchy().waitFor();
  await settle(5000); // first WebGL frame, default materials and thumbnails
  await waitUntilSaved();
  observe("startingEntities", (await hierarchy().getByRole("treeitem").allInnerTexts()).map((t) => t.split("\n")[0]));
  observe("inspectorRightAfterOpening", (await inspector().innerText()).split("\n").slice(0, 2).join(" / "));
  observe("startingAssets", await assetsPanel().locator('button[title*="を選択／"]').allInnerTexts());
  observe("sceneViewModeDefault", await page.getByRole("combobox", { name: "シーン表示モード" }).evaluate((s) => s.selectedOptions[0].textContent));
  observe("renderQualityDefault", await page.getByRole("combobox", { name: "シーン描画品質" }).evaluate((s) => s.selectedOptions[0].textContent));
  await capture("new-project", "editor-opened", "A4", "作成直後の編集画面。上部に「ブラウザに保存済み」と「プロジェクトを書き出す」", {
    プロジェクト名: banner().getByText(BOOK.projectName, { exact: true }),
    ブラウザに保存済み: banner().getByRole("status"),
    素材を追加: banner().getByRole("button", { name: "素材を追加", exact: true }),
    プロジェクトを開く: banner().getByRole("button", { name: "プロジェクトを開く" }),
    プロジェクトを書き出す: banner().getByRole("button", { name: "プロジェクトを書き出す" }),
    XRiftへ公開: banner().getByRole("button", { name: "XRiftへ公開" }),
    topBar: banner(),
  });
}

/** B 「画面の構成」: Box selected, the four regions. Also reads the starting values. */
async function pageEditorLayout() {
  console.log("B editor-layout");
  const defaults = {};
  for (const name of ["Plane", "Box", "Light", "SpawnPoint"]) {
    await selectEntity(name);
    defaults[name] = await readTransform();
    if (name === "Plane" || name === "Box") {
      const label = inspector().getByText("Collision", { exact: true });
      defaults[name].collision = await label.locator("xpath=following-sibling::*[1]").innerText().catch(() => null);
      defaults[name].material = await selectedMaterialName();
    }
    if (name === "Light") {
      defaults.Light.type = await inspector().getByRole("combobox", { name: /^Light Type/ }).evaluate((s) => s.selectedOptions[0].textContent);
      defaults.Light.color = await inspector().locator('input[type="color"]').first().inputValue();
      defaults.Light.intensity = await inspector().getByRole("spinbutton", { name: "Intensity（強さ）", exact: true }).inputValue();
      defaults.Light.direction = await Promise.all(["X", "Y", "Z"].map((axis) => inspector().getByRole("spinbutton", { name: `照らす方向 ${axis}`, exact: true }).inputValue()));
      defaults.Light.castShadow = await inspector().getByRole("checkbox", { name: /Cast Shadow/ }).isChecked();
    }
  }
  observe("defaults", defaults);

  await selectEntity("Box");
  await capture(
    "editor-layout",
    "editor-baseline",
    "B",
    "Boxを選んだ編集画面。Hierarchy・シーン・Inspector・Assetsの4領域",
    {
      Hierarchy: hierarchyPanel(),
      シーン: sceneView(),
      Inspector: inspector(),
      Assets: assetsPanel(),
      Boxの行: entityLine("Box"),
      Play: playButton(),
      シーン設定の歯車: gear(),
      Box: await entitySceneRect("Box"),
    },
    { wait: 1000 },
  );
}

async function selectedMaterialName() {
  return inspector()
    .getByRole("combobox", { name: /のマテリアル$/ })
    .first()
    .evaluate((select) => select.selectedOptions[0]?.textContent ?? null);
}

/** C 「動かす・大きさを変える・元に戻す」. */
async function pageTransformBasics() {
  console.log("C transform-basics");
  const toolbar = sceneView().getByRole("toolbar", { name: "シーンの操作" });
  const moveTool = toolbar.getByRole("button", { name: "移動", exact: true });
  observe("transformTools", {
    移動: { title: await moveTool.getAttribute("title"), pressedByDefault: (await moveTool.getAttribute("aria-pressed")) === "true", shortcut: "W" },
    回転: { title: await toolbar.getByRole("button", { name: "回転", exact: true }).getAttribute("title"), shortcut: "E" },
    拡縮: { title: await toolbar.getByRole("button", { name: "拡縮", exact: true }).getAttribute("title"), shortcut: "R" },
  });

  // C1: the move gizmo on the selected Box, then a short drag of the red (X) arrow.
  await selectEntity("Box");
  let gizmo = await gizmoParts();
  const boxRect = await entitySceneRect("Box");
  await capture("transform-basics", "box-gizmo", "C1", "Boxを選ぶと移動ギズモの矢印（赤X・緑Y・青Z）が出る", {
    Boxの行: entityLine("Box"),
    移動ツール: moveTool,
    回転ツール: toolbar.getByRole("button", { name: "回転", exact: true }),
    拡縮ツール: toolbar.getByRole("button", { name: "拡縮", exact: true }),
    Box: boxRect,
    移動ギズモ: unionRects(gizmo.redRect, gizmo.greenRect),
    赤い矢印X: gizmo.redRect ? { rect: gizmo.redRect } : null,
    位置: vectorRow("位置"),
  });
  let dragged = null;
  if (gizmo.red.centroid && gizmo.green.centroid && boxRect) {
    // The arrows start at the centre of the Box (their shafts are inside it), so
    // take hold of the red arrow head and pull it away from that centre.
    const centreX = gizmo.canvas.x + gizmo.green.centroid[0]; // the green arrow points straight up
    const centreY = boxRect.rect[1] + boxRect.rect[3] / 2;
    const redX = gizmo.canvas.x + gizmo.red.centroid[0];
    const redY = gizmo.canvas.y + gizmo.red.centroid[1];
    const length = Math.hypot(redX - centreX, redY - centreY);
    const ux = (redX - centreX) / length;
    const uy = (redY - centreY) / length;
    const startX = redX;
    const startY = redY;
    await page.mouse.move(startX, startY);
    await settle(300);
    await page.mouse.down();
    for (let i = 1; i <= 10; i += 1) await page.mouse.move(startX + ux * 6 * i, startY + uy * 6 * i);
    await settle(200);
    await page.mouse.up();
    await settle(700);
    dragged = (await readTransform()).position;
    observe("gizmoDragStatus", await statusBarText());
    gizmo = await gizmoParts();
    await capture("transform-basics", "box-dragged", "C1", "赤い矢印をドラッグするとBoxがX方向へ動き、位置Xの数値も変わる", {
      Box: await entitySceneRect("Box"),
      赤い矢印X: gizmo.redRect ? { rect: gizmo.redRect } : null,
      位置X: vectorField("位置", "X"),
      位置: vectorRow("位置"),
      ステータス: page.getByRole("contentinfo").getByRole("status"),
    });
  }
  observe("gizmoDrag", { worked: Boolean(dragged) && dragged[0] !== "0", positionAfterDrag: dragged, red: gizmo.red.box, green: gizmo.green.box });

  // C2: numbers. The scale chain is open by default, so the three axes are independent.
  const scaleLock = inspector().getByRole("button", { name: /^Scale比率/ });
  observe("scaleLock", {
    label: await scaleLock.getAttribute("aria-label"),
    title: await scaleLock.getAttribute("title"),
    lockedByDefault: (await scaleLock.getAttribute("aria-pressed")) === "true",
  });
  if ((await scaleLock.getAttribute("aria-pressed")) === "true") await scaleLock.click();
  await setVector("位置", BOOK.box.position);
  await setVector("大きさ", BOOK.box.scale);
  await capture("transform-basics", "box-transform", "C2", "Boxの位置 -2.5 / 0.5 / -3、大きさ 1.4 / 1 / 0.6", {
    Transform: transformRows(),
    位置: vectorRow("位置"),
    大きさ: vectorRow("大きさ"),
    Scale比率を固定: scaleLock,
    Box: await entitySceneRect("Box"),
  });

  // C3: turn it 45°, then take that back with 「元に戻す」.
  const undo = banner().getByRole("button", { name: "元に戻す" });
  const redo = banner().getByRole("button", { name: "やり直す" });
  observe("undoRedo", { undoTitle: await undo.getAttribute("title"), redoTitle: await redo.getAttribute("title") });
  // Measuring where the Box is drawn switches its eye off and on, and that is
  // recorded in the edit history. So measure first, then repeat the edit, so
  // that the rotation is the newest entry when 「元に戻す」 is pressed.
  const boxBeforeRotation = await entitySceneRect("Box");
  await setVector("回転", [null, BOOK.box.rotationTrialY, null]);
  const boxRotated = await entitySceneRect("Box");
  await setVector("回転", [null, 0, null]);
  await setVector("回転", [null, BOOK.box.rotationTrialY, null]);
  await capture("transform-basics", "box-rotated", "C3", "回転Yを45にしたBox", {
    回転: vectorRow("回転"),
    回転Y: vectorField("回転", "Y"),
    元に戻す: undo,
    Box: boxRotated,
  });
  await undo.click();
  await settle(600);
  const afterUndo = (await readTransform()).rotation;
  await capture("transform-basics", "box-undo", "C3", "上部の「元に戻す」で回転Yが0に戻る", {
    元に戻す: undo,
    やり直す: redo,
    編集履歴: banner().getByRole("group", { name: "編集履歴" }),
    回転: vectorRow("回転"),
    回転Y: vectorField("回転", "Y"),
    ステータス: page.getByRole("contentinfo").getByRole("status"),
    Box: boxBeforeRotation,
  });
  // The keyboard does the same once the cursor is out of the number field.
  await redo.click();
  await settle(400);
  await entityRow("Box").focus();
  await page.keyboard.press(undoKey);
  await settle(600);
  observe("undo", { afterButton: afterUndo, afterKeyboard: (await readTransform()).rotation, key: undoKey });
  if ((await readTransform()).rotation[1] !== "0") throw new Error("The Box rotation was not undone");

  // C4: the floor. Its rotation (-90 / 0 / 0) stays; only the scale changes.
  await selectEntity("Plane");
  await setVector("大きさ", BOOK.floor.scale);
  observe("floorColliderSize", (await inspector().innerText()).match(/Scale適用後のサイズ[^\n]*/)?.[0] ?? null);
  await selectEntity("Light"); // its gizmo is far above the view while the camera moves
  await plazaCamera();
  await selectEntity("Plane");
  await capture("transform-basics", "floor-wide", "C4", "Planeの大きさを 20 / 20 / 1 にした広い床とBox（引いた視点）", {
    Planeの行: entityLine("Plane"),
    大きさ: vectorRow("大きさ"),
    回転: vectorRow("回転"),
    床: await entitySceneRect("Plane"),
    Box: await entitySceneRect("Box"),
  });
}

const skyList = () => store().getByRole("region", { name: "Skybox Shader一覧" });
const skyCard = (name) => skyList().locator("[data-catalog-card]").filter({ hasText: name });
const skyDetail = () => store().getByLabel("選択したSkybox Shaderの詳細");

/** G 「空と光」: a daytime sky from the store, then the Light turned towards the plaza. */
async function pageSkyLight() {
  console.log("G sky-light");

  // G1: 素材を追加 → アセットストア → 空と自然 → Skybox Shader → 「昼の青空」 → Skyboxに設定.
  const addMenu = await openAddMenu();
  observe("addMenu", (await addMenu.innerText()).split("\n").filter(Boolean));
  await capture("sky-light", "add-menu", "G1", "上部の「素材を追加」メニュー。「アセットストア」を選ぶ", {
    素材を追加: banner().getByRole("button", { name: "素材を追加", exact: true }),
    アセットストア: addMenu.getByRole("menuitem", { name: "アセットストア" }),
    メニュー: addMenu,
  });
  await addMenu.getByRole("menuitem", { name: "アセットストア" }).click();
  await store().waitFor();
  const groups = store().getByRole("navigation", { name: "素材と機能" }).getByRole("group");
  observe("storeGroups", await groups.evaluateAll((list) => list.map((g) => `${g.getAttribute("aria-label")}: ${[...g.querySelectorAll("button")].map((b) => b.innerText.split("\n")[0]).join(" / ")}`)));
  await storeCategory("Skybox Shader").click();
  await settle(1500);
  const allSkies = (await skyList().locator("[data-catalog-card]").allInnerTexts()).map((text) => text.split("\n")[0]);
  observe("skyStore", {
    total: allSkies.length,
    positionOfTheSkyInTheFullList: allSkies.findIndex((title) => title.startsWith(BOOK.sky.name)) + 1,
    categories: await store().getByRole("combobox", { name: "Skybox Shaderのカテゴリ" }).locator("option").allInnerTexts(),
  });
  const pack = store().getByRole("button", { name: BOOK.sky.pack });
  await capture("sky-light", "sky-store", "G1", "アセットストア → 空と自然 → Skybox Shader。「一日の空・7つの時間帯」を押すと候補が7つに絞られる", {
    空と自然: store().getByRole("navigation", { name: "素材と機能" }).getByRole("group", { name: "空と自然" }),
    SkyboxShader: storeCategory("Skybox Shader"),
    一日の空7つの時間帯: pack,
    一覧: skyList(),
    閉じる: store().getByRole("button", { name: "「アセットストア」を閉じる" }),
  }, { wait: 2500 });
  await pack.click();
  await settle(1500);
  observe("skyPack", {
    searchText: await store().getByRole("textbox", { name: "Skybox Shaderを検索" }).inputValue(),
    cards: (await skyList().locator("[data-catalog-card]").allInnerTexts()).map((text) => text.replace(/\n+/g, " / ")),
  });
  await skyCard(BOOK.sky.name).click();
  await settle(2500); // the preview is drawn by the shader itself
  const check = store().getByRole("checkbox", { name: /追加後にSkyboxへ設定/ });
  const apply = store().getByRole("button", { name: "Skyboxに設定", exact: true });
  await apply.scrollIntoViewIfNeeded();
  observe("skyCheckboxCheckedByDefault", await check.isChecked());
  observe("skyDetail", (await skyDetail().innerText()).split("\n").filter(Boolean).slice(0, 12));
  await capture("sky-light", "sky-apply", "G1", "「昼の青空」のカードを選び、「追加後にSkyboxへ設定」にチェックがある状態で「Skyboxに設定」を押す", {
    昼の青空: skyCard(BOOK.sky.name),
    追加後にSkyboxへ設定: check.locator("xpath=ancestor::label[1]"),
    Skyboxに設定: apply,
    詳細: skyDetail(),
    閉じる: store().getByRole("button", { name: "「アセットストア」を閉じる" }),
  });
  await check.check();
  await apply.click();
  await skyDetail().getByText(/Skyboxに設定しました/).waitFor({ timeout: 60_000 });
  await settle(1500);
  observe("skyApplied", { storeStaysOpen: (await store().count()) > 0, status: await statusBarText() });
  await closeStore();
  await capture("sky-light", "sky-result", "G1", "空が「昼の青空」になったシーン。Assetsの「Skybox Shader」フォルダーに空のマテリアルが入る", {
    空のマテリアル: assetsPanel().locator(`button[title*="${BOOK.sky.name}"]`),
    空: sceneCanvas(),
  }, { wait: 1500 });

  // G2: the Light. Only its rotation changes; colour and strength stay as they are.
  await selectEntity("Light");
  const direction = ["X", "Y", "Z"].map((axis) => inspector().getByRole("spinbutton", { name: `照らす方向 ${axis}`, exact: true }));
  await capture("sky-light", "light-before", "G2", "Lightを選んだ最初の状態（回転 -37.24 / 31.51 / 0）。開始位置の側（+Z）を向いたBoxの面が暗い", {
    Lightの行: entityLine("Light"),
    回転: vectorRow("回転"),
    照らす方向: [direction[0], direction[2]],
    Box: await entitySceneRect("Box"),
  });
  await setVector("回転", BOOK.light.rotation);
  await settle(800);
  observe("lightAfter", {
    ...(await readTransform()),
    color: await inspector().locator('input[type="color"]').first().inputValue(),
    intensity: await inspector().getByRole("spinbutton", { name: "Intensity（強さ）", exact: true }).inputValue(),
    direction: await Promise.all(direction.map((field) => field.inputValue())),
  });
  observe("lightRotationNotes", LIGHT_NOTES);
  await capture("sky-light", "light-after", "G2", "Lightの回転を -10 / 20 / 0 にすると、上と開始位置の側から光が当たり、Boxの手前の面と床が明るくなる", {
    回転: vectorRow("回転"),
    回転X: vectorField("回転", "X"),
    回転Y: vectorField("回転", "Y"),
    照らす方向: [direction[0], direction[2]],
    Box: await entitySceneRect("Box"),
  });
  await waitUntilSaved();
}

// How the Light's rotation was chosen. These values were tried by hand in the
// same Studio version (1.0.22) with the daytime sky, the default Light colour
// (#fff7ed) and strength (2.4); this script only applies the chosen one.
const LIGHT_NOTES = {
  convention:
    "The Light is a three.js DirectionalLight inside the Entity. Its lamp sits 1 m above the Entity (three.js default position 0 / 1 / 0) and it aims at 「照らす方向」 (0 / 0 / -1). So with rotation 0 / 0 / 0 the light travels along (0, -1, -1): 45° downwards, towards -Z. The Entity's rotation (X, then Y, in degrees) turns that vector. The Entity's position does not change the direction.",
  whyTheStartIsDark:
    "Rotation -37.24 / 31.51 / 0 turns (0, -1, -1) into about (-0.37, -0.93, -0.05): almost straight down, slightly from +X. Tops and +X faces are lit, but faces that look towards +Z (the starting point) get about 5% of the light and look black.",
  tried: [
    { rotation: [0, 0, 0], result: "45° from the starting side. +Z faces bright, but +X faces get no light (black) and the floor is the darkest of all candidates." },
    { rotation: [0, 30, 0], result: "+Z and +X faces both lit, floor as dark as with 0 / 0 / 0." },
    { rotation: [-10, 20, 0], result: "chosen: light falls at about 54° from above, from the starting side and a little from the right. Floor clearly brighter, +Z faces and the rabbit bright, +X faces a shade darker so the box reads as a solid. Shadows are about 0.7 × the height." },
    { rotation: [-10, 30, 0], result: "close to the chosen one; +Z and +X faces almost equally bright, so the box looks flatter." },
    { rotation: [-20, 20, 0], result: "steeper (about 62°): floor a little brighter, +Z faces and the rabbit a little greyer." },
    { rotation: [-20, 0, 0], result: "+X faces get no light (black)." },
    { rotation: [-30, 30, 0], result: "too steep: +Z faces and the rabbit turn grey-brown." },
  ],
};

/** D 「床の当たり判定と開始位置」: collider, spawn point, Play, Stop. */
async function pageColliderSpawn() {
  console.log("D collider-spawn");

  // D1
  await selectEntity("Plane");
  const collisionLabel = inspector().getByText("Collision", { exact: true });
  const collisionValue = collisionLabel.locator("xpath=following-sibling::*[1]");
  const colliderButtons = ["固定Mesh Colliderにする", "外す", "これだけにする"].map((label) => inspector().getByRole("button", { name: label, exact: true }));
  observe("floorCollision", {
    value: await collisionValue.innerText().catch(() => null),
    buttons: await Promise.all(colliderButtons.map((button) => button.innerText().catch(() => null))),
  });
  await capture("collider-spawn", "floor-collision", "D1", "PlaneのMesh Renderer。CollisionにBox Colliderと表示される", {
    MeshRenderer: inspector().getByRole("heading", { name: "Mesh Renderer" }),
    Collision: [collisionLabel, collisionValue],
    BoxCollider: collisionValue,
    固定MeshColliderにする: colliderButtons[0],
    外す: colliderButtons[1],
    これだけにする: colliderButtons[2],
    BoxColliderの設定: inspector().getByRole("heading", { name: "Box Collider" }),
  });

  // D2
  await selectEntity("SpawnPoint");
  observe("spawnDefault", await readTransform());
  await setVector("位置", BOOK.spawn.position);
  await setVector("回転", BOOK.spawn.rotation);
  await capture("collider-spawn", "spawn-transform", "D2", "SpawnPointの位置 0 / 0.1 / 4、回転 0 / 0 / 0。奥にBoxが見える", {
    SpawnPointの行: entityLine("SpawnPoint"),
    Transform: transformRows(),
    位置: vectorRow("位置"),
    回転: vectorRow("回転"),
    Box: await entitySceneRect("Box"),
  });
  await waitUntilSaved();

  // D3: Play. The player looks towards -Z, so the Box at Z -3 is ahead on the left.
  await startPlay();
  observe("playHint", await sceneView().getByRole("status").allInnerTexts());
  await capture("collider-spawn", "play-start", "D3", "Playを押した直後。開始位置から-Z方向を向き、左前にBoxが見える", {
    Stop: stopButton(),
    PlayWindow: sceneCanvas(),
    操作の案内: playHint(),
  }, { wait: 1200 });
  // The book also says to click the view first so the mouse is captured. Headless Chromium
  // refuses pointer lock, and walking works without it, so the click is left out unless
  // CAPTURE_PLAY_CLICK=1 (use it together with --headed).
  if (process.env.CAPTURE_PLAY_CLICK === "1") {
    const box = await sceneCanvas().boundingBox();
    await page.mouse.click(box.x + box.width / 2, box.y + box.height * 0.3);
    await settle(500);
  }
  observe("playPointerLocked", await page.evaluate(() => Boolean(document.pointerLockElement)));
  const beforeWalk = await canvasShot();
  for (let step = 0; step < WALK_BURSTS; step += 1) await walk("w", WALK_BURST_MILLISECONDS);
  const afterWalk = await canvasShot();
  observe("walkChangedTheView", (await analyse("diff", { a: beforeWalk.b64, b: afterWalk.b64 })).count > 2000);
  await capture("collider-spawn", "play-walk", "D3", "Wキーで前へ歩いた後。Boxに近づいている", { PlayWindow: sceneCanvas(), Stop: stopButton(), 操作の案内: playHint() });

  // D4
  await capture("collider-spawn", "play-stop", "D4", "Play中の上部。Stopで編集へ戻る", {
    Stop: stopButton(),
    PlayWindowの見出し: sceneView().getByRole("heading", { name: "Play Window" }),
    閲覧のみの注意: inspector().getByText(/閲覧のみです/),
  });
  await stopPlay();
  await capture("collider-spawn", "back-to-edit", "D4", "Stopの後。Play前の選択と視点に戻る", { Play: playButton(), SpawnPointの行: entityLine("SpawnPoint") });
}

// W is tapped in short bursts so the player stops in front of the Box.
const WALK_BURSTS = Number(process.env.CAPTURE_WALK_BURSTS ?? 2);
const WALK_BURST_MILLISECONDS = Number(process.env.CAPTURE_WALK_MS ?? 150);

/** The colour field of a material shown in the Inspector. */
const materialColor = () => inspector().locator('input[type="color"]').first();
const openMaterialButton = () => inspector().getByRole("button", { name: "割り当て中のマテリアルをInspectorで開く" });
const backButton = () => inspector().getByRole("button", { name: /へ戻る$/ });

/** E 「色を変える」: the Box becomes light brown, the floor green. */
async function pageMaterialColor() {
  console.log("E material-color");

  // Where the Box is drawn (the camera does not move on this page). The floor is measured at
  // the end: its starting grey is too close to the sky near the horizon to be told apart.
  const boxRect = await entitySceneRect("Box");

  // E1: Box → the button to the right of its material field opens 「Box Material」.
  await selectEntity("Box");
  const slot = inspector().getByRole("combobox", { name: "Defaultのマテリアル" });
  await openMaterialButton().scrollIntoViewIfNeeded();
  observe("materialButton", {
    ariaLabel: await openMaterialButton().getAttribute("aria-label"),
    tooltip: await openMaterialButton().getAttribute("title"),
    text: await openMaterialButton().innerText(),
    fieldLabel: await slot.getAttribute("aria-label"),
    fieldOptions: await slot.locator("option").allInnerTexts(),
  });
  await capture("material-color", "box-material-field", "E1", "Boxを選び、Mesh Renderer → マテリアル欄（Box Material）の右にあるボタンを押す", {
    Boxの行: entityLine("Box"),
    MeshRenderer: inspector().getByRole("heading", { name: "Mesh Renderer" }),
    マテリアル見出し: inspector().getByRole("heading", { name: "マテリアル", exact: true }),
    マテリアル欄: slot,
    マテリアルを開くボタン: openMaterialButton(),
  });
  await openMaterialButton().click();
  await settle(700);
  const baseColorHeading = inspector().getByRole("heading", { name: /^Base Color/ });
  await baseColorHeading.scrollIntoViewIfNeeded();
  observe("materialInspector", {
    header: (await inspector().innerText()).split("\n").filter(Boolean).slice(0, 4),
    backButton: await backButton().innerText(),
    headings: (await inspector().getByRole("heading", { level: 4 }).allInnerTexts()).map((text) => text.replace(/\n/g, " ")),
    baseColorBefore: await materialColor().inputValue(),
    // What the 「RGB」 row consists of: the colour box only, or also a text field?
    baseColorControls: await baseColorHeading.locator("xpath=ancestor::section[1]").locator("input, button, select").evaluateAll((list) => list.map((el) => `${el.tagName.toLowerCase()}${el.type ? `[${el.type}]` : ""} ${el.getAttribute("aria-label") ?? el.title ?? el.innerText}`.trim())).catch(() => null),
    rgbRowText: await materialColor().locator("xpath=..").innerText().catch(() => null),
  });

  // E2
  await materialColor().fill(BOOK.box.color);
  await settle(800);
  await capture("material-color", "box-color", "E2", "「Box Material」のBase Color（基本色）のRGBを #c9a27a にする。シーンのBoxが明るい茶色になる", {
    BaseColor見出し: baseColorHeading,
    RGB: materialColor().locator("xpath=.."),
    色の欄: materialColor(),
    Boxへ戻る: backButton(),
    Box: boxRect,
  });

  // E3: the same for the floor.
  await selectEntity("Plane");
  await openMaterialButton().scrollIntoViewIfNeeded();
  observe("floorMaterial", await selectedMaterialName());
  await capture("material-color", "floor-material-field", "E3", "Planeを選び、マテリアル欄（Plane Material）の右にあるボタンを押す", {
    Planeの行: entityLine("Plane"),
    マテリアル欄: inspector().getByRole("combobox", { name: "Defaultのマテリアル" }),
    マテリアルを開くボタン: openMaterialButton(),
  });
  await openMaterialButton().click();
  await settle(700);
  await inspector().getByRole("heading", { name: /^Base Color/ }).scrollIntoViewIfNeeded();
  observe("floorColorBefore", await materialColor().inputValue());
  await materialColor().fill(BOOK.floor.color);
  await settle(800);
  await capture("material-color", "floor-color", "E3", "「Plane Material」のBase ColorのRGBを #8fb573 にする。床が緑になる", {
    BaseColor見出し: inspector().getByRole("heading", { name: /^Base Color/ }),
    RGB: materialColor().locator("xpath=.."),
    色の欄: materialColor(),
    Planeへ戻る: backButton(),
  });

  // E4: the result, and the way back to the Entity.
  observe("backButtonOfTheFloor", await backButton().innerText());
  await capture("material-color", "colors-result", "E4", "空の下の、明るい茶色のBoxと緑の床。Inspector上部の「Planeへ戻る」でEntityの表示へ戻る", {
    Planeへ戻る: backButton(),
    Box: boxRect,
    空: sceneCanvas(),
  });
  await backButton().click();
  await settle(500);
  observe("afterBackButton", (await inspector().innerText()).split("\n").filter(Boolean).slice(0, 2));

  // The same view without the outline of the selected floor (the Light is outside the view).
  const floorRect = await entitySceneRect("Plane");
  await selectEntity("Light");
  await capture("material-color", "colors-scene", "E4", "色を変えた後のシーン。青空の下に茶色のBoxと緑の床（選択の枠なし）", {
    床: floorRect,
    Box: boxRect,
    空: sceneCanvas(),
  });
  for (const entry of manifest.captures) {
    if (entry.group === "material-color" && ["floor-color", "colors-result"].includes(entry.name)) entry.targets.床 = toPixels(await unionBox(floorRect));
  }
  await waitUntilSaved();
}

/** F 「画像の看板」: a rabbit picture from the store on a Plane named 看板. */
async function pageSign() {
  console.log("F sign");

  // F1: アセットストア → 3Dと演出 → 透過画像 → 「うさぎ」 → プロジェクトに追加.
  await openStore("透過画像");
  const cards = store().locator("[data-catalog-card]");
  observe("transparentImages", { count: await cards.count(), names: (await cards.allInnerTexts()).map((text) => text.split("\n")[0]) });
  const search = store().getByRole("textbox", { name: "透過画像を検索" });
  await search.fill(BOOK.sign.image);
  await settle(800);
  const rabbit = cards.first();
  await rabbit.click();
  const detail = store().getByLabel("選択したアセットの詳細");
  await detail.getByRole("img", { name: `${BOOK.sign.image}のプレビュー` }).waitFor();
  await settle(1500);
  const addRabbit = detail.getByRole("button", { name: "プロジェクトに追加", exact: true });
  await addRabbit.scrollIntoViewIfNeeded();
  observe("rabbitDetail", (await detail.innerText()).split("\n").filter(Boolean));
  await capture("sign", "rabbit-store", "F1", "アセットストア → 3Dと演出 → 透過画像 → 「うさぎ」で検索 → カード → 「プロジェクトに追加」", {
    "3Dと演出": store().getByRole("navigation", { name: "素材と機能" }).getByRole("group", { name: "3Dと演出" }),
    透過画像: storeCategory("透過画像"),
    検索欄: search,
    うさぎのカード: rabbit,
    プロジェクトに追加: addRabbit,
    詳細: detail,
  });
  await addRabbit.click();
  await detail.getByRole("status").filter({ hasText: "追加しました" }).waitFor({ timeout: 60_000 });
  observe("rabbitAdded", { message: await detail.getByRole("status").innerText(), storeStaysOpen: (await store().count()) > 0 });
  await capture("sign", "rabbit-added", "F1", "追加後の表示。ストアは開いたままなので右上の×で閉じる", {
    追加の表示: detail.getByRole("status"),
    閉じる: store().getByRole("button", { name: "「アセットストア」を閉じる" }),
  });
  await closeStore();

  // F2: 素材を追加 → Entityを作成 → 基本形状 → Plane, named 看板.
  const menu = await openAddMenu();
  await menu.getByRole("button", { name: "Entityを作成", exact: true }).click();
  await menu.getByRole("button", { name: /^基本形状/ }).click();
  await settle(300);
  const planeItem = menu.getByRole("menuitem", { name: "Plane", exact: true });
  await capture("sign", "plane-menu", "F2", "素材を追加 → Entityを作成 → 基本形状 → Plane", {
    素材を追加: banner().getByRole("button", { name: "素材を追加", exact: true }),
    Entityを作成: menu.getByRole("button", { name: "Entityを作成", exact: true }),
    基本形状: menu.getByRole("button", { name: /^基本形状/ }),
    Plane: planeItem,
    メニュー: menu,
  });
  await planeItem.click();
  await settle(800);
  observe("newPlane", { ...(await readTransform()), material: await selectedMaterialName(), hierarchy: await hierarchyOutline() });
  await capture("sign", "plane-added", "F2", "追加直後のPlane（Hierarchyの一番下、床と同じ向きで寝ている）。Inspector上部の名前欄で「看板」に変える", {
    新しいPlaneの行: entityLine("Plane", 1),
    Entity名: entityNameField(),
    Transform: transformRows(),
  });
  await renameSelectedEntity(BOOK.sign.name);

  // F3: stand it up on the Box. The picture side faces +Z, towards the starting point.
  await setVector("位置", BOOK.sign.position);
  await setVector("回転", BOOK.sign.rotation);
  await setVector("大きさ", BOOK.sign.scale);
  await capture("sign", "sign-transform", "F3", "名前を「看板」にして、位置 -2.5 / 1.7 / -3、回転 0 / 0 / 0、大きさ 1.4 / 1.4 / 1", {
    Entity名: entityNameField(),
    Transform: transformRows(),
    位置: vectorRow("位置"),
    回転: vectorRow("回転"),
    大きさ: vectorRow("大きさ"),
    看板の行: entityLine(BOOK.sign.name),
    看板: await entitySceneRect(BOOK.sign.name),
  });

  // F4: the rabbit material.
  const slot = inspector().getByRole("combobox", { name: "Defaultのマテリアル" });
  await slot.scrollIntoViewIfNeeded();
  observe("signMaterialOptions", await slot.locator("option").allInnerTexts());
  await slot.selectOption({ label: BOOK.sign.image });
  await settle(1500);
  await capture("sign", "sign-material", "F4", "看板のマテリアル欄で「うさぎ」を選ぶ。背景は透明になり、うさぎがBoxの上に立つ", {
    マテリアル欄: slot,
    マテリアル見出し: inspector().getByRole("heading", { name: "マテリアル", exact: true }),
    看板: await entitySceneRect(BOOK.sign.name),
    Box: await entitySceneRect("Box"),
  });
  observe("hierarchyAfterSign", await hierarchyOutline());
  await waitUntilSaved();
}

async function hierarchyOutline() {
  return hierarchy()
    .getByRole("treeitem")
    .evaluateAll((items) =>
      items.map((item) => {
        const label = [...item.querySelectorAll("button")].map((b) => b.getAttribute("aria-label")).find((l) => l && l.includes("、")) ?? item.innerText.split("\n")[0];
        return `${"  ".repeat(Number(item.getAttribute("aria-level") ?? 1) - 1)}${label}`;
      }),
    );
}

/** H 「ストアのベンチと木を置く」. */
async function pageImportAssets() {
  console.log("H import-assets");

  // H1: 3Dセット → 「ベンチ」.
  await openStore("3Dセット");
  observe("setStore", {
    count: await store().getByRole("region", { name: "3Dセット一覧" }).getByRole("status").innerText(),
    categories: await store().getByRole("combobox", { name: "3Dセットのカテゴリ" }).locator("option").allInnerTexts(),
    names: await listTitles("3Dセット一覧"),
  });
  await store().getByRole("combobox", { name: "3Dセットのカテゴリ" }).selectOption({ index: 2 });
  await settle(600);
  observe("setStoreNature", await listTitles("3Dセット一覧"));
  await store().getByRole("combobox", { name: "3Dセットのカテゴリ" }).selectOption({ index: 0 });
  const search = store().getByRole("textbox", { name: "3Dセットを検索" });
  await search.fill(BOOK.bench.search);
  await settle(800);
  const benchCard = listCard("3Dセット一覧", BOOK.bench.card);
  await benchCard.click();
  await waitForThumbnail(benchCard);
  const addBench = store().getByRole("button", { name: `${BOOK.bench.card}をシーンへ追加` });
  observe("benchSearch", { count: await store().getByRole("region", { name: "3Dセット一覧" }).getByRole("status").innerText(), names: await listTitles("3Dセット一覧") });
  await capture("import-assets", "bench-store", "H1", "アセットストア → 3Dと演出 → 3Dセット → 「ベンチ」で検索 → 「ベンチ」のカード → 「ベンチをシーンへ追加」", {
    "3Dセット": storeCategory("3Dセット"),
    検索欄: search,
    ベンチのカード: benchCard,
    ベンチをシーンへ追加: addBench,
  }, { wait: 3000 });
  await addBench.click();
  await entityRow(BOOK.bench.card).waitFor({ timeout: 60_000 });
  await settle(2500);
  observe("benchAdded", { storeStaysOpen: (await store().count()) > 0, status: await statusBarText(), transform: await readTransform() });

  // H2: the same list → 「木」.
  await openStore("3Dセット");
  await store().getByRole("textbox", { name: "3Dセットを検索" }).fill(BOOK.tree.search);
  await settle(800);
  const treeCard = listCard("3Dセット一覧", BOOK.tree.card);
  await treeCard.click();
  await waitForThumbnail(treeCard);
  const addTree = store().getByRole("button", { name: `${BOOK.tree.card}をシーンへ追加` });
  observe("treeSearch", { count: await store().getByRole("region", { name: "3Dセット一覧" }).getByRole("status").innerText(), names: await listTitles("3Dセット一覧") });
  await capture("import-assets", "tree-store", "H2", "同じ3Dセットで「木」を検索 → 「木」のカード → 「木をシーンへ追加」", {
    検索欄: store().getByRole("textbox", { name: "3Dセットを検索" }),
    木のカード: treeCard,
    木をシーンへ追加: addTree,
  }, { wait: 3000 });
  await addTree.click();
  await entityRow(BOOK.tree.card).waitFor({ timeout: 60_000 });
  await settle(2500);
  observe("treeAdded", { storeStaysOpen: (await store().count()) > 0, status: await statusBarText(), transform: await readTransform() });
  await closeStore();
  observe("hierarchyAfterSets", await hierarchyOutline());

  // H3: move the parents. The bench already faces +Z (the starting point), so its rotation stays 0.
  await selectEntity(BOOK.tree.card);
  await setVector("位置", BOOK.tree.leftPosition);
  await selectEntity(BOOK.bench.card);
  await setVector("位置", BOOK.bench.position);
  await settle(800);
  await capture("import-assets", "bench-transform", "H3", "親の行「ベンチ」を選び、位置 0 / 0 / -7（回転と大きさはそのまま）。子は「ベンチ本体」", {
    親ベンチの行: entityLine(BOOK.bench.card),
    子ベンチ本体の行: entityLine("ベンチ本体"),
    親子の行: [entityLine(BOOK.bench.card), entityLine("ベンチ本体")],
    Transform: transformRows(),
    位置: vectorRow("位置"),
    ベンチ: await entitySceneRect(BOOK.bench.card),
  });
  await selectEntity(BOOK.tree.card);
  await capture("import-assets", "tree-transform", "H3", "親の行「木」を選び、位置 -2.5 / 0 / -9。子は「本体」", {
    親木の行: entityLine(BOOK.tree.card),
    子本体の行: entityRow("本体").locator("xpath=ancestor::*[@role='treeitem'][1]"),
    Transform: transformRows(),
    位置: vectorRow("位置"),
    木: await entitySceneRect(BOOK.tree.card),
  });

  // H4: right-click the tree parent → 複製, move the copy, name both.
  const menu = await openHierarchyMenu(BOOK.tree.card);
  const duplicate = menu.getByRole("menuitem", { name: "複製" });
  observe("hierarchyMenu", (await menu.getByRole("menuitem").allInnerTexts()).map((t) => t.replace(/\n/g, " ")));
  await capture("import-assets", "tree-duplicate-menu", "H4", "親の行「木」を右クリック → 「複製」", { 複製: duplicate, メニュー: menu, 木の行: entityLine(BOOK.tree.card) });
  await duplicate.click();
  await settle(800);
  observe("afterDuplicate", { selectedName: await entityNameField().inputValue(), transform: await readTransform(), hierarchy: await hierarchyOutline() });
  await renameSelectedEntity(BOOK.tree.right);
  await setVector("位置", BOOK.tree.rightPosition);
  await selectEntity(BOOK.tree.card);
  await renameSelectedEntity(BOOK.tree.left);
  await selectEntity(BOOK.tree.right);
  await settle(800);
  await capture("import-assets", "trees-placed", "H4", "複製した木を 2.5 / 0 / -9 に置き、「木（左）」「木（右）」と名前を付けた広場", {
    木左の行: entityLine(BOOK.tree.left),
    木右の行: entityLine(BOOK.tree.right),
    Entity名: entityNameField(),
    位置: vectorRow("位置"),
    木右: await entitySceneRect(BOOK.tree.right),
    木左: await entitySceneRect(BOOK.tree.left),
    ベンチ: await entitySceneRect(BOOK.bench.card),
  });
  await waitUntilSaved();
}

/** I: the finished plaza in Play, then the export dialog. */
async function pageFinishCheck() {
  console.log("I finish-check");

  // I3: Play from the starting point: the finished plaza.
  await startPlay();
  await capture("finish-check", "play-result", "I3", "完成した広場を開始位置からPlayで見たところ", {
    PlayWindow: sceneCanvas(),
    Stop: stopButton(),
    操作の案内: playHint(),
  }, { wait: 1500 });
  // Look around a little, as a visitor would.
  await playDrag(-160, 0);
  await capture("finish-check", "play-look-left", "I3", "Play中に視点を左へ向けたところ（看板）", { PlayWindow: sceneCanvas() });
  await playDrag(160, 0);

  // I4: Stop, then 「プロジェクトを書き出す」.
  await stopPlay();
  await waitUntilSaved();
  const exportButton = banner().getByRole("button", { name: "プロジェクトを書き出す" });
  await capture("finish-check", "export-button", "I4", "Stopで編集へ戻り、上部の「プロジェクトを書き出す」を押す", {
    プロジェクトを書き出す: exportButton,
    ブラウザに保存済み: banner().getByRole("status"),
    Play: playButton(),
  });
  await exportButton.click();
  const dialog = page.getByRole("dialog").filter({ hasText: "プロジェクトを書き出す" });
  await dialog.getByRole("link", { name: "ダウンロード" }).waitFor({ timeout: 120_000 });
  await settle(800);
  observe("exportDialog", (await dialog.innerText()).split("\n").filter(Boolean));
  await capture("finish-check", "export-dialog", "I4", "「プロジェクトを書き出す」。.xriftstudioファイルを「ダウンロード」で保存する（押していない）", {
    ダウンロード: dialog.getByRole("link", { name: "ダウンロード" }),
    ファイル名: dialog.getByText(/\.xriftstudio/).last(),
    閉じる: dialog.getByRole("button", { name: "閉じる" }),
    ダイアログ: dialog,
  });
  await dialog.getByRole("button", { name: "閉じる" }).click();
  await dialog.waitFor({ state: "detached" });
}

/** J 「作品を紹介して公開する」: publication fields and the publish dialog. */
async function pagePublish() {
  console.log("J publish (dialog only, nothing is uploaded)");

  // J1: the gear at the bottom left → シーン設定 → 公開情報.
  await openSceneSettings();
  const title = inspector().getByRole("textbox", { name: "ワールド名" });
  const description = inspector().getByRole("textbox", { name: "説明" });
  observe("publicationDefaults", { title: await title.inputValue(), description: await description.inputValue() });
  await title.fill(BOOK.worldTitle);
  await title.press("Tab");
  await description.fill(BOOK.worldDescription);
  await description.press("Tab");
  const heading = inspector().getByRole("heading", { name: "公開情報" });
  await heading.scrollIntoViewIfNeeded();
  await capture("publish", "publication-metadata", "J1", "歯車 → シーン設定 → 公開情報。ワールド名と説明を入力", {
    歯車: gear(),
    公開情報: heading,
    ワールド名: title,
    説明: description,
    サムネイル: inspector().getByRole("heading", { name: "サムネイル" }),
  });
  await waitUntilSaved();
  await closeSceneSettings();
  observe("topBarAfterWorldName", (await banner().innerText()).split("\n").filter(Boolean).slice(0, 3));

  // J2: XRiftへ公開 → シーンから撮影. The key field stays empty and the upload
  // button is never pressed.
  const publish = banner().getByRole("button", { name: "XRiftへ公開" });
  await capture("publish", "publish-button", "J2", "右上の「XRiftへ公開」", { XRiftへ公開: publish, ブラウザに保存済み: banner().getByRole("status") });
  await publish.click();
  const dialog = page.getByRole("dialog", { name: "XRiftへ公開" });
  await dialog.waitFor();
  await settle(1200);
  observe("publishDialogText", (await dialog.innerText()).split("\n").filter(Boolean));
  const shoot = dialog.getByRole("button", { name: "シーンから撮影" });
  const key = dialog.getByRole("textbox", { name: "XRift APIキー" });
  const upload = dialog.getByRole("button", { name: "ワールドをアップロード" });
  const asNew = dialog.getByText(/新しいワールドとして送信/).first();
  await capture("publish", "publish-dialog", "J2", "「XRiftへ公開」ダイアログ（開いた直後）", {
    ダイアログ: dialog,
    公開する作品: dialog.getByRole("region", { name: "公開する作品" }),
    シーンから撮影: shoot,
    APIキー: key,
    新しいワールドとして送信: asNew,
    ワールドをアップロード: upload,
  });
  await shoot.click();
  await dialog.getByRole("img").first().waitFor({ timeout: 30_000 });
  await settle(1500);
  observe("publishDialogButtons", await dialog.getByRole("button").allInnerTexts());
  observe("publishKeyPlaceholder", await key.getAttribute("placeholder"));
  observe("publishUploadEnabled", await upload.isEnabled());
  if ((await key.inputValue()) !== "") throw new Error("The API key field must stay empty");
  await capture("publish", "publish-thumbnail", "J2", "「シーンから撮影」を押した後。サムネイルのプレビューが入る", {
    サムネイル: dialog.getByRole("img").first(),
    シーンから撮影: shoot,
    ダイアログ: dialog,
  });
  await key.scrollIntoViewIfNeeded();
  await capture("publish", "publish-controls", "J2", "APIキーの欄（空のまま）、「新しいワールドとして送信」、押していない「ワールドをアップロード」", {
    APIキー: key,
    設定画面で取得: dialog.getByRole("link", { name: "設定画面で取得" }),
    新しいワールドとして送信: asNew,
    ワールドをアップロード: upload,
    閉じる: dialog.getByRole("button", { name: "閉じる" }),
    ダイアログ: dialog,
  });
  await dialog.getByRole("button", { name: "閉じる" }).click();
  await waitUntilSaved();
}

/** K: pictures of the finished plaza for the cover and the opening page. */
async function pageBeauty() {
  console.log("K beauty");

  // No grid, no start marker, nothing selected in view. These switches are in
  // the side panels, so they are set before the view is enlarged or resized.
  await openSceneSettings();
  const grid = inspector().getByRole("checkbox", { name: "グリッドを表示" });
  await grid.scrollIntoViewIfNeeded();
  observe("gridToggle", { label: "シーン設定 → ギズモとグリッド → グリッドを表示", checkedByDefault: await grid.isChecked() });
  await capture("beauty", "grid-toggle", "K", "シーン設定 → ギズモとグリッド → 「グリッドを表示」", {
    グリッドを表示: grid.locator("xpath=ancestor::label[1]"),
    見出し: inspector().getByRole("heading", { name: "ギズモとグリッド" }),
    歯車: gear(),
  });
  await grid.uncheck();
  await closeSceneSettings();

  // Play first, while the start marker is still switched on.
  await selectEntity("Light"); // its icon and gizmo are far above the view
  await setEnlarged(true);
  await startPlay();
  await capture("beauty", "landscape-play", "K3", "開始位置からのPlay（シーンだけを広げた表示、グリッドなし。左上に操作の案内が重なる）", { 画像: sceneCanvas(), 操作の案内: playHint() }, { wait: 1500 });
  await stopPlay();
  await page.setViewportSize(PORTRAIT_VIEWPORT);
  await settle(2500);
  await startPlay();
  await capture("beauty", "portrait-play", "K3", "縦長：開始位置からのPlay（グリッドなし。左上に操作の案内が重なる）", { 画像: sceneCanvas(), 操作の案内: playHint() }, { wait: 1500 });
  await stopPlay();
  await page.setViewportSize(VIEWPORT);
  await settle(2500);
  await setEnlarged(false);

  // The editing view: hide the start marker with its eye in the Hierarchy, and
  // set the camera while the panels are still there (the Light stays selected,
  // its icon and gizmo are outside the picture).
  const spawnEye = hierarchy().getByRole("button", { name: /^SpawnPointを(有効|無効)にする$/ });
  await spawnEye.click();
  await selectEntity("Light");
  await zoomOut(-2);
  await panDown(0.12); // the horizon moves down, more sky
  await selectEntity("Light");

  // K1: landscape.
  await setEnlarged(true);
  observe("beautyCameraLandscape", await readCamera());
  await capture("beauty", "landscape-wide", "K1", "完成した広場と青空（編集画面、シーンだけを広げた表示。グリッド・開始位置の目印・選択枠なし）", { 画像: sceneCanvas() }, { wait: 1500 });
  await orbit(20, 0);
  await orbit(0, -3);
  observe("beautyCameraFront", await readCamera());
  await capture("beauty", "landscape-front", "K1", "完成した広場を正面から見たところ（編集画面、シーンだけを広げた表示）", { 画像: sceneCanvas() }, { wait: 1500 });

  // K2: portrait, for the cover. The view is narrower, so the camera steps back
  // until the sign, the bench and both trees fit; the upper part stays sky.
  await page.setViewportSize(PORTRAIT_VIEWPORT);
  await settle(2500);
  await zoomOut(6);
  observe("portraitCanvas", await sceneCanvas().boundingBox());
  observe("beautyCameraPortrait", await readCamera());
  await capture("beauty", "portrait-plaza", "K2", "縦長（表紙用）：上の約4割が空、その下に看板・ベンチ・2本の木が収まる（編集画面、正面の視点）", { 画像: sceneCanvas() }, { wait: 1500 });

  // Put the editor back as the book leaves it.
  await page.setViewportSize(VIEWPORT);
  await settle(2500);
  await setEnlarged(false);
  await spawnEye.click();
  await settle(500);
  await openSceneSettings();
  await inspector().getByRole("checkbox", { name: "グリッドを表示" }).check();
  await closeSceneSettings();
  await waitUntilSaved();
}

/** 「このビューだけを広げる」 / 「パネルを戻す」 at the left of the scene toolbar. */
async function setEnlarged(on) {
  await sceneView().getByRole("button", { name: on ? "このビューだけを広げる" : "パネルを戻す" }).click();
  await settle(1500);
}

/** Slide the picture down (positive) or up by a fraction of the view height. */
async function panDown(fraction) {
  const { height } = await sceneCanvas().boundingBox();
  await sceneDrag(0, fraction * height, "right");
}

/** The final values of every Entity, read from the Inspector. */
async function recordFinalTransforms() {
  const rows = await hierarchy()
    .getByRole("treeitem")
    .evaluateAll((items) => items.map((item) => ({ level: Number(item.getAttribute("aria-level") ?? 1), label: [...item.querySelectorAll("button")].map((b) => b.getAttribute("aria-label")).find((l) => l && l.includes("、")) ?? "" })));
  const seen = {};
  const final = [];
  for (const row of rows) {
    const name = row.label.split("、")[0];
    const nth = seen[name] ?? 0;
    seen[name] = nth + 1;
    await entityRow(name, nth).click();
    await settle(250);
    final.push({ name, kind: row.label.split("、")[1], level: row.level, ...(await readTransform()) });
  }
  observe("finalTransforms", final);
}

// ---------------------------------------------------------------------------
// Run
// ---------------------------------------------------------------------------

try {
  await pageNewProject();
  manifest.browser = {
    version: browser.version(),
    userAgent: await page.evaluate(() => navigator.userAgent),
    platform: await page.evaluate(() => navigator.platform),
    webglRenderer: await page.evaluate(() => {
      const gl = document.createElement("canvas").getContext("webgl2");
      const info = gl?.getExtension("WEBGL_debug_renderer_info");
      return gl ? gl.getParameter(info ? info.UNMASKED_RENDERER_WEBGL : gl.RENDERER) : null;
    }),
    fontFamily: await page.evaluate(() => getComputedStyle(document.body).fontFamily),
  };
  await pageEditorLayout();
  await pageTransformBasics();
  await pageSkyLight();
  await pageColliderSpawn();
  await pageMaterialColor();
  await pageSign();
  await pageImportAssets();
  await pageFinishCheck();
  await pagePublish();
  await recordFinalTransforms();
  await pageBeauty();
  console.log(`Done: ${manifest.captures.length} captures in ${options.out}`);
} catch (error) {
  console.error(`FAILED: ${error?.stack ?? error}`);
  manifest.failure = String(error?.stack ?? error).slice(0, 2000);
  mkdirSync(options.out, { recursive: true });
  await page.screenshot({ path: path.join(options.out, "failure.png") }).catch(() => {});
  process.exitCode = 1;
} finally {
  manifest.durationSeconds = Math.round((Date.now() - startedAt) / 1000);
  mkdirSync(options.out, { recursive: true });
  writeFileSync(path.join(options.out, "capture-manifest.json"), `${JSON.stringify(manifest, null, 2)}\n`);
  console.log(`Took ${manifest.durationSeconds} s`);
  await context.close();
  await browser.close();
}
