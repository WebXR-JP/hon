#!/usr/bin/env node
// Capture the XRift Studio screens used by the beginner book
// "はじめてのXRift Studio" from the live browser editor.
//
// The book builds one small world, 「夕暮れの小さな家」: the floor and the box a
// new world starts with are kept and grown into a yard under a sunset sky. The
// box becomes the wooden deck in front of the door; a small house, two garden
// trees, a campfire, a bed, a bookshelf and a ceiling lamp come from the store.
// Nothing is created and deleted.
//
// The script starts from a fresh browser profile, follows the book step by
// step (A new-project, B editor-layout, C transform-basics, G sky-light,
// D collider-spawn, E material-color, H import-assets, F furnish,
// I finish-check, J publish, K beauty) and saves one full-window PNG per
// documented state as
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
//                       pressed in the first Play (default 2 × 300 ms)
//   CAPTURE_PLAY_CLICK=1  click the Play view before walking (needs --headed,
//                       headless Chromium refuses the mouse capture)
//
// Rules this script keeps:
// - Real application state only: no mocked data, no DOM edits, no injected CSS.
// - Assets come from the in-app asset store, opened with the 「アセットストア」
//   button of the Assets panel, as the book describes. The 「素材を追加」 menu
//   of the top bar is never opened.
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
  // C: the starting Box becomes the wooden deck in front of the door, the floor gets wide.
  box: { position: [0.5, 0.05, 2.5], scale: [2, 0.1, 1.5], rotationTrialY: 45, color: "#b08a5a" },
  floor: { scale: [30, 30, 1], color: "#a8d88a" },
  // G: a sunset sky, and the Light turned so that it shines low from the
  // starting side. Its colour and strength stay as they are.
  sky: { pack: "一日の空・7つの時間帯", name: "茜の夕空" },
  light: { rotation: [10, 30, 0] },
  // D: the player starts here and looks towards -Z (rotation 0), straight at
  // the door: the door opening is at X 0.5, not on the centre line of the house.
  spawn: { position: [0.5, 0.1, 10], rotation: [0, 0, 0] },
  // H: the house and the two garden trees.
  house: { search: "小屋", card: "小屋（家の骨組み）", position: [0, 0, 0] },
  tree: { search: "庭木", card: "庭木（風にそよぐ・軽量版）", right: "庭木（右）", left: "庭木（左）", rightPosition: [5, 0, -1], leftPosition: [-7, 0, 1] },
  // F: the campfire outside, then the things inside. The room has no light of
  // its own, so the ceiling lamp goes in first; the bed and the bookshelf are
  // then placed in a lit room. The lamp's Y is the height of its lowest point:
  // 1.9 hangs it just under the ceiling. `model` is the row that carries the
  // 3D model when it is not named like the set.
  furnish: [
    { key: "fire", name: "焚き火", search: "焚き火", card: "焚き火", model: "石の炉と薪", position: [-2, 0, 5], indoors: false },
    { key: "lamp", name: "天井の灯り", search: "天井の灯り", card: "天井の灯り", position: [0, 1.9, 0], indoors: true },
    { key: "bed", name: "ベッド", search: "ベッド", card: "ベッド（羽毛布団とひざ掛け）", position: [-1.2, 0, -0.4], indoors: true },
    { key: "shelf", name: "本棚", search: "本棚", card: "本棚（本と小物つき）", position: [0, 0, -1.3], indoors: true },
  ],
  // J
  worldTitle: "夕暮れの小さな家",
  worldDescription: "夕焼けの下に、小さな家と焚き火と庭木があります。家の中にも入れます。",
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
// The 「録画」 panel has a section with the same name as the recording view, so take the first.
const sceneView = () => page.getByRole("region", { name: /^(シーン|Play Window|録画ビュー)$/ }).first();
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

const store = () => page.getByRole("dialog", { name: "アセットストア" });
const storeCategory = (category) =>
  store()
    .getByRole("navigation", { name: "素材と機能" })
    .getByRole("button", { name: new RegExp(`^${escapeRegExp(category)}`) });

/** The 「アセットストア」 button in the header of the Assets panel. */
const storeButton = () => assetsPanel().getByRole("button", { name: "アセットストア", exact: true });

/** Assets panel → 「アセットストア」, then a category in the left column. */
const storeOpenings = [];
async function openStore(category) {
  if (!(await store().count())) {
    await storeButton().click();
    await store().waitFor();
    await settle(800);
    // Which category the store shows when it opens (the pressed one in the left column).
    const pressed = await store().getByRole("navigation", { name: "素材と機能" }).locator('button[aria-pressed="true"]').allInnerTexts();
    storeOpenings.push({ opensOn: pressed.map((text) => text.split("\n")[0]), thenChosen: category });
    observe("storeOpenings", storeOpenings);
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

const eyeButton = (name, nth = 0) =>
  hierarchy().getByRole("button", { name: new RegExp(`^${escapeRegExp(name)}を(有効|無効)にする$`) }).nth(nth);

/**
 * Where an Entity is drawn in the 3D view, as a CSS-pixel page rectangle.
 * The Entity is hidden with its eye button in the Hierarchy, the two pictures
 * are compared, and the eye is switched on again. The rectangle includes the
 * shadow and the selection outline. Returns null when nothing changes.
 *
 * `nth` picks a row when several share the name (a set and its model). Things
 * that move by themselves (leaves in the wind, the fire) would be taken for a
 * difference, so the Entities named in `quiet` are hidden while measuring.
 */
async function entitySceneRect(name, { nth = 0, quiet = [] } = {}) {
  const eye = eyeButton(name, nth);
  const others = [];
  for (const other of quiet) {
    const button = eyeButton(other);
    if ((await button.count()) && /無効にする$/.test((await button.getAttribute("aria-label")) ?? "")) others.push(button);
  }
  for (const button of others) await button.click();
  if (others.length) await settle(500);
  const shown = await canvasShot();
  await eye.click();
  await settle(700);
  const hidden = await canvasShot();
  await eye.click();
  await settle(700);
  for (const button of others) await button.click();
  if (others.length) await settle(500);
  await restPointer(); // no hover highlight on the row in the next picture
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

/** Park the pointer over the status bar, where nothing reacts to it. */
async function restPointer({ click = false } = {}) {
  const { width, height } = page.viewportSize();
  if (click) await page.mouse.click(width / 2, height - 12); // also takes the keyboard focus off the last button
  else await page.mouse.move(width / 2, height - 12);
}

/**
 * Camera position as the 「診断」 panel shows it. The panel is refreshed twice a
 * second and first shows the reading it had when it was last open, so wait for
 * a fresh one that no longer changes.
 */
async function readCamera() {
  const button = sceneView().getByRole("button", { name: "シーン診断表示" });
  const wasOpen = (await button.getAttribute("aria-pressed")) === "true";
  if (!wasOpen) await button.click();
  await settle(1300);
  let text = null;
  let previous = null;
  for (let attempt = 0; attempt < 8; attempt += 1) {
    text = (await sceneView().innerText()).match(/Camera ([^\n·]*)/)?.[1]?.trim() ?? null;
    if (text && text === previous) break;
    previous = text;
    await settle(450);
  }
  if (!wasOpen) await button.click();
  await restPointer({ click: true });
  await settle(300);
  return text;
}

// Named views of the editing camera. `target` is the point on the ground the
// camera looks at (X, Z), `azimuth` is how far the camera stands towards +X
// from the +Z side (0 = straight in front of the house), `elevation` is its
// angle above the ground, `lift` raises the point it looks at (metres above
// the 0.7 m a new project starts with) and `zoom` is the number of wheel steps
// from the starting distance of 11 m (about 5% each, negative = closer).
const VIEW = {
  // The deck, the starting point and the wide floor: used until the house is added.
  yard: { target: [0.5, 4], elevation: 12, azimuth: 30, zoom: 2 },
  // A close, low look at the thin deck: the Light pair and the deck's colour.
  deck: { target: [0.5, 2.5], elevation: 14, azimuth: 25, zoom: -22 },
  // The house with both trees and the fire, three-quarter view (with the panels).
  house: { target: [0, 1], elevation: 12, azimuth: 30, zoom: 5 },
  // Inside the room, from the corner next to the door. The room is too small
  // for one picture of everything: one view looks up at the lamp under the
  // ceiling, the other looks down at the bed and the bookshelf on the floor.
  insideLamp: { target: [-0.5, -0.6], elevation: 4, azimuth: 46, lift: 0.9, zoom: -27 },
  inside: { target: [-0.6, -0.6], elevation: 5, azimuth: 50, lift: 0.42, zoom: -26 },
  // Beauty shots (the view is enlarged, so it is wider): three-quarter, front, and portrait for the cover.
  wide: { target: [0, 1], elevation: 12, azimuth: 30, zoom: 0 },
  front: { target: [0, 1], elevation: 10, azimuth: 6, zoom: 0 },
  cover: { target: [0, 1], elevation: 7, azimuth: 30, lift: 1, zoom: 8 },
  // The same, further back: a 9:16 frame is narrower, and the fire must stay in it.
  coverTall: { target: [0, 1], elevation: 7, azimuth: 30, lift: 1, zoom: 15 },
};

const cameraState = { top: false, target: [0, 0], azimuth: 0, elevation: 90, zoom: 0, lift: 0 };

/**
 * Select the Light, whose gizmo sits 8 m up, outside every view used here.
 * A right-drag opens the scene's context menu, and that menu first selects
 * whatever is under the pointer; the gizmo of that Entity could then be right
 * where the next left-drag starts, and the drag would move the Entity instead
 * of the camera. So the selection is parked on the Light before each turn.
 */
async function parkSelection() {
  await entityRow("Light").click();
  await settle(300);
}

/**
 * Move the editing camera to a view. The first call starts from the camera a
 * new project opens with (7, 5, 7 looking at the origin); later calls undo the
 * previous view first. Everything is done with the mouse, as a reader would:
 * left-drag turns, right-drag slides, the wheel changes the distance. The
 * panels must be visible (the Light is selected in the Hierarchy on the way),
 * and the Light is left selected.
 */
async function lookAt(view, label) {
  const { height } = await sceneCanvas().boundingBox();
  const perMetre = (407 / 747 / 5) * height; // right-drag pixels per metre at the starting distance
  await parkSelection();
  const sameTarget = cameraState.top && view.target[0] === cameraState.target[0] && view.target[1] === cameraState.target[1];
  if (sameTarget && !cameraState.lift && !view.lift) {
    // Same point on the ground: turn and change the distance, nothing else.
    await orbit(cameraState.azimuth - view.azimuth, 0);
    await orbit(0, view.elevation - cameraState.elevation);
    await zoomOut((view.zoom ?? 0) - cameraState.zoom);
    return rememberView(view, label);
  }
  if (!cameraState.top) {
    await orbit(45, 0); // onto the +Z axis
    await orbit(0, 72); // straight down (stops at the top)
    cameraState.top = true;
  } else {
    await zoomOut(-cameraState.zoom);
    if (cameraState.lift) {
      await sceneDrag(0, -cameraState.lift * perMetre, "right");
      await parkSelection();
    }
    await orbit(cameraState.azimuth, 0);
    await orbit(0, 90);
  }
  let dx = -(view.target[0] - cameraState.target[0]) * perMetre;
  let dy = -(view.target[1] - cameraState.target[1]) * perMetre;
  while (Math.abs(dx) > 1 || Math.abs(dy) > 1) {
    const stepX = Math.max(-420, Math.min(420, dx));
    const stepY = Math.max(-100, Math.min(500, dy)); // the drag starts near the top of the view
    await sceneDrag(stepX, stepY, "right");
    dx -= stepX;
    dy -= stepY;
  }
  await parkSelection();
  await orbit(0, -(90 - view.elevation));
  await orbit(-view.azimuth, 0);
  if (view.lift) {
    await sceneDrag(0, view.lift * perMetre, "right");
    await parkSelection();
  }
  await zoomOut(view.zoom ?? 0);
  return rememberView(view, label);
}

async function rememberView(view, label) {
  Object.assign(cameraState, { target: view.target, azimuth: view.azimuth, elevation: view.elevation, zoom: view.zoom ?? 0, lift: view.lift ?? 0 });
  await settle(800); // the reading follows the camera with a short delay
  const camera = await readCamera();
  if (label) observe(`camera:${label}`, { view, camera });
  return camera;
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
  // 「保存待ち」 is narrower than 「ブラウザに保存済み」, so the buttons left of it
  // move when the save finishes: wait for it, or the picture and the targets disagree.
  await banner().getByRole("status").filter({ hasText: "保存済み" }).first().waitFor({ timeout: 6000 }).catch(() => {});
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
/**
 * The violet panel at the top left of the Play view (its last line is the live
 * status). A wide Play Window has a second status in its header, so the panel
 * is found by its first line.
 */
const playHint = () => sceneView().getByText("編集データと分けた動作確認用のコピー", { exact: true }).locator("xpath=..");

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
  await capture("transform-basics", "box-transform", "C2", `Boxの位置 ${BOOK.box.position.join(" / ")}、大きさ ${BOOK.box.scale.join(" / ")}（家の玄関の前に置く、薄い木のデッキ）`, {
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
  await lookAt(VIEW.yard, "yard");
  await selectEntity("Plane");
  await capture("transform-basics", "floor-wide", "C4", `Planeの大きさを ${BOOK.floor.scale.join(" / ")} にした広い床とBox（引いた視点）`, {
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

/** G 「空と光」: a sunset sky from the store, then the Light turned low, towards the front of the house-to-be. */
async function pageSkyLight() {
  console.log("G sky-light");

  // G1: Assets panel → アセットストア → 空と自然 → Skybox Shader → 「茜の夕空」 → Skyboxに設定.
  observe("storeButton", {
    text: await storeButton().innerText(),
    ariaLabel: await storeButton().getAttribute("aria-label"),
    tooltip: await storeButton().getAttribute("title"),
    // The controls of the Assets header, left to right.
    assetsHeader: await storeButton().locator("xpath=..").locator("button, input").evaluateAll((list) =>
      list.map((el) => (el.tagName === "INPUT" ? `[${el.getAttribute("placeholder") ?? el.getAttribute("aria-label")}]` : el.innerText.trim() || `(${el.getAttribute("aria-label")})`)),
    ),
  });
  await capture("sky-light", "store-button", "G1", "下のAssetsパネルの見出しにある「アセットストア」ボタン。ここからストアを開く", {
    アセットストア: storeButton(),
    Assets: assetsPanel(),
  });
  await openStore("Skybox Shader");
  const groups = store().getByRole("navigation", { name: "素材と機能" }).getByRole("group");
  observe("storeGroups", await groups.evaluateAll((list) => list.map((g) => `${g.getAttribute("aria-label")}: ${[...g.querySelectorAll("button")].map((b) => b.innerText.split("\n")[0]).join(" / ")}`)));
  await settle(300);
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
  await capture("sky-light", "sky-apply", "G1", `「${BOOK.sky.name}」のカードを選び、「追加後にSkyboxへ設定」にチェックがある状態で「Skyboxに設定」を押す`, {
    [BOOK.sky.name]: skyCard(BOOK.sky.name),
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
  await capture("sky-light", "sky-result", "G1", `空が「${BOOK.sky.name}」になったシーン。Assetsの「Skybox Shader」フォルダーに空のマテリアルが入る`, {
    空のマテリアル: assetsPanel().locator(`button[title*="${BOOK.sky.name}"]`),
    空: sceneCanvas(),
  }, { wait: 1500 });

  // G2: the Light. Only its rotation changes; colour and strength stay as they are.
  // The deck is thin, so the camera moves close to it for this pair.
  await lookAt(VIEW.deck, "deck");
  await selectEntity("Light");
  const direction = ["X", "Y", "Z"].map((axis) => inspector().getByRole("spinbutton", { name: `照らす方向 ${axis}`, exact: true }));
  await capture("sky-light", "light-before", "G2", "Lightを選んだ最初の状態（回転 -37.24 / 31.51 / 0）。光はほぼ真上から当たり、開始位置の側（+Z）を向いたデッキの面が暗い", {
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
  await capture("sky-light", "light-after", "G2", `Lightの回転を ${BOOK.light.rotation.join(" / ")} にすると、夕日のように開始位置の側から低く光が当たり、デッキの手前の面が明るくなる。床は少し落ち着いた明るさになる`, {
    回転: vectorRow("回転"),
    回転X: vectorField("回転", "X"),
    回転Y: vectorField("回転", "Y"),
    照らす方向: [direction[0], direction[2]],
    Box: await entitySceneRect("Box"),
  });
  await lookAt(VIEW.yard, "yard after the Light");
  await waitUntilSaved();
}

// How the Light's rotation was chosen. The values were tried with the finished
// house in the same Studio version (1.0.22) under the sunset sky, with the
// default Light colour (#fff7ed) and strength (2.4); this script only applies
// the chosen one. "front", "floor" and "side" are the share of the light that
// reaches a wall facing the starting point (+Z), the ground and a wall facing +X.
const LIGHT_NOTES = {
  convention:
    "The Light is a three.js DirectionalLight inside the Entity. Its lamp sits 1 m above the Entity (three.js default position 0 / 1 / 0) and it aims at 「照らす方向」 (0 / 0 / -1). So with rotation 0 / 0 / 0 the light travels along (0, -1, -1): 45° downwards, towards -Z. The Entity's rotation (X, then Y, in degrees) turns that vector. The Entity's position does not change the direction.",
  whyTheStartIsDark:
    "Rotation -37.24 / 31.51 / 0 turns (0, -1, -1) into about (-0.37, -0.93, -0.05): almost straight down, slightly from +X. The ground is bright, but faces that look towards +Z (the starting point), like the front of the house, get about 5% of the light and look black.",
  tried: [
    { rotation: [-10, 20, 0], share: { front: 0.53, floor: 0.81, side: 0.24 }, result: "a daytime direction: bright floor, but the front of the house is only half lit and the mood is noon, not evening." },
    { rotation: [10, 30, 0], share: { front: 0.73, floor: 0.59, side: 0.35 }, result: "chosen: the light comes from the starting side at about 36° above the ground and a little from the right. The front of the house is bright and readable, the floor keeps a fresh green, the right wall is a shade darker so the house reads as a solid." },
    { rotation: [10, 20, 0], share: { front: 0.78, floor: 0.58, side: 0.24 }, result: "very close to the chosen one; the right wall is darker." },
    { rotation: [20, 30, 0], share: { front: 0.82, floor: 0.45, side: 0.35 }, result: "lower sun (about 27°): the house front is the brightest, but the floor turns dark olive and prints dark." },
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
  await settle(800);
  // The editing view draws no marker for the starting point; the move gizmo of
  // the selected SpawnPoint is the only thing that shows where it is.
  const spawnGizmo = await gizmoParts();
  observe("spawnMarker", { drawnInTheEditingView: Boolean(await entitySceneRect("SpawnPoint")), gizmoFound: Boolean(spawnGizmo.redRect && spawnGizmo.greenRect) });
  await capture("collider-spawn", "spawn-transform", "D2", `SpawnPointの位置 ${BOOK.spawn.position.join(" / ")}、回転 ${BOOK.spawn.rotation.join(" / ")}。選んだSpawnPointの移動ギズモが開始位置に出て、その先にBox（デッキ）が見える`, {
    SpawnPointの行: entityLine("SpawnPoint"),
    Transform: transformRows(),
    位置: vectorRow("位置"),
    回転: vectorRow("回転"),
    開始位置のギズモ: unionRects(spawnGizmo.redRect, spawnGizmo.greenRect),
    Box: await entitySceneRect("Box"),
  });
  await waitUntilSaved();

  // D3: Play. The player looks towards -Z, straight at the deck.
  await startPlay();
  observe("playHint", await sceneView().getByRole("status").allInnerTexts());
  await capture("collider-spawn", "play-start", "D3", "Playを押した直後。開始位置から-Z方向を向き、正面の先にBox（デッキ）が見える", {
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
  await capture("collider-spawn", "play-walk", "D3", "Wキーで前へ歩いた後。Box（デッキ）に近づいている", { PlayWindow: sceneCanvas(), Stop: stopButton(), 操作の案内: playHint() });

  // D4
  await capture("collider-spawn", "play-stop", "D4", "Play中の上部。Stopで編集へ戻る", {
    Stop: stopButton(),
    PlayWindowの見出し: sceneView().getByRole("heading", { name: "Play Window" }),
    閲覧のみの注意: inspector().getByText(/閲覧のみです/),
  });
  await stopPlay();
  await capture("collider-spawn", "back-to-edit", "D4", "Stopの後。Play前の選択と視点に戻る", { Play: playButton(), SpawnPointの行: entityLine("SpawnPoint") });
}

// W is pressed in two bursts so the player stops a few metres in front of the deck.
const WALK_BURSTS = Number(process.env.CAPTURE_WALK_BURSTS ?? 2);
const WALK_BURST_MILLISECONDS = Number(process.env.CAPTURE_WALK_MS ?? 300);

/** The colour field of a material shown in the Inspector. */
const materialColor = () => inspector().locator('input[type="color"]').first();
const openMaterialButton = () => inspector().getByRole("button", { name: "割り当て中のマテリアルをInspectorで開く" });
const backButton = () => inspector().getByRole("button", { name: /へ戻る$/ });

/** E 「色を変える」: the Box becomes a wooden brown, the floor a fresh green. */
async function pageMaterialColor() {
  console.log("E material-color");

  // The deck is thin and far in the wide view, so its colour is changed in the close view.
  await lookAt(VIEW.deck, "deck for its colour");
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
  await capture("material-color", "box-color", "E2", `「Box Material」のBase Color（基本色）のRGBを ${BOOK.box.color} にする。シーンのBoxが木のデッキらしい茶色になる`, {
    BaseColor見出し: baseColorHeading,
    RGB: materialColor().locator("xpath=.."),
    色の欄: materialColor(),
    Boxへ戻る: backButton(),
    Box: boxRect,
  });

  // E3: the same for the floor, in the wide view.
  await lookAt(VIEW.yard, "yard for the floor colour");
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
  await capture("material-color", "floor-color", "E3", `「Plane Material」のBase ColorのRGBを ${BOOK.floor.color} にする。床が明るい緑になる`, {
    BaseColor見出し: inspector().getByRole("heading", { name: /^Base Color/ }),
    RGB: materialColor().locator("xpath=.."),
    色の欄: materialColor(),
    Planeへ戻る: backButton(),
    床: await entitySceneRect("Plane"),
  });

  // E4: the result, and the way back to the Entity.
  const boxInYard = await entitySceneRect("Box");
  const floorInYard = await entitySceneRect("Plane");
  observe("backButtonOfTheFloor", await backButton().innerText());
  await capture("material-color", "colors-result", "E4", "夕焼けの空の下の、茶色のBox（デッキ）と緑の床。Inspector上部の「Planeへ戻る」でEntityの表示へ戻る", {
    Planeへ戻る: backButton(),
    Box: boxInYard,
    床: floorInYard,
    空: sceneCanvas(),
  });
  await backButton().click();
  await settle(500);
  observe("afterBackButton", (await inspector().innerText()).split("\n").filter(Boolean).slice(0, 2));

  // The same view without the outline of the selected floor (the Light is outside the view).
  await selectEntity("Light");
  await capture("material-color", "colors-scene", "E4", "色を変えた後のシーン。夕焼けの空の下に茶色のBox（デッキ）と緑の床（選択の枠なし）", {
    床: floorInYard,
    Box: boxInYard,
    空: sceneCanvas(),
  });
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

const setSearch = () => store().getByRole("textbox", { name: "3Dセットを検索" });
const setList = () => store().getByRole("region", { name: "3Dセット一覧" });
const treeNames = () => [BOOK.tree.card, BOOK.tree.right, BOOK.tree.left];
/** Everything that moves by itself; hidden while another Entity is measured in the 3D view. */
const movingThings = () => [...treeNames(), BOOK.furnish[0].card];

/**
 * Open the store's 3Dセット list, search and select a card. Returns the card,
 * its add button and what the search found.
 */
async function findSet(item) {
  await openStore("3Dセット");
  await setSearch().fill(item.search);
  await settle(800);
  const names = await listTitles("3Dセット一覧");
  const card = listCard("3Dセット一覧", item.card);
  await card.click();
  await waitForThumbnail(card);
  return {
    card,
    add: store().getByRole("button", { name: `${item.card}をシーンへ追加` }),
    found: { search: item.search, count: await setList().getByRole("status").innerText(), names },
  };
}

/** Press the add button of the selected set and wait until its parent row is in the Hierarchy. */
async function addSet(item, add) {
  const before = await hierarchyOutline();
  await add.click();
  await entityRow(item.card).waitFor({ timeout: 90_000 });
  await settle(2500);
  const after = await hierarchyOutline();
  const result = {
    storeStaysOpen: (await store().count()) > 0,
    status: await statusBarText(),
    selectedAfterAdding: await entityNameField().inputValue().catch(() => null),
    placedAt: await readTransform().catch(() => null),
    newRows: after.filter((row) => !before.includes(row)),
  };
  await closeStore();
  return result;
}

/** H 「家と木を置く」: the house from the store, a garden tree, and its copy. */
async function pageImportAssets() {
  console.log("H import-assets");
  const house = BOOK.house;
  const tree = BOOK.tree;
  await lookAt(VIEW.house, "house");

  // H1: Assets panel → アセットストア → 3Dセット → 「小屋」.
  await capture("import-assets", "store-button", "H1", "Assetsパネルの「アセットストア」ボタンからストアを開く", {
    アセットストア: storeButton(),
    Assets: assetsPanel(),
  });
  await openStore("3Dセット");
  observe("setStore", {
    count: await setList().getByRole("status").innerText(),
    categories: await store().getByRole("combobox", { name: "3Dセットのカテゴリ" }).locator("option").allInnerTexts(),
    names: await listTitles("3Dセット一覧"),
  });
  const houseSet = await findSet(house);
  observe("houseSearch", houseSet.found);
  observe("houseDetail", (await store().innerText()).split("\n").filter((line) => /原点|Collider|ライト|灯り/.test(line)).slice(0, 6));
  await capture("import-assets", "house-store", "H1", `アセットストア → 3Dと演出 → 3Dセット → 「${house.search}」で検索 → 「${house.card}」のカード → 「${house.card}をシーンへ追加」`, {
    "3Dセット": storeCategory("3Dセット"),
    検索欄: setSearch(),
    小屋のカード: houseSet.card,
    小屋をシーンへ追加: houseSet.add,
  }, { wait: 3000 });
  observe("houseAdded", await addSet(house, houseSet.add));

  // H2: the parent row carries the whole house. Its model and two lamps are the children.
  await selectEntity(house.card); // the first row with this name is the parent
  await setVector("位置", house.position);
  await settle(1200);
  const houseChildren = [entityLine(house.card, 1), entityLine("灯り 1"), entityLine("灯り 2")];
  await capture("import-assets", "house-transform", "H2", `親の行「${house.card}」を選び、位置 ${house.position.join(" / ")}（回転と大きさはそのまま）。子は同じ名前のモデルと「灯り 1」「灯り 2」。玄関の前にBoxのデッキが来る`, {
    親小屋の行: entityLine(house.card, 0),
    子の行: houseChildren,
    親子の行: [entityLine(house.card, 0), ...houseChildren],
    Transform: transformRows(),
    位置: vectorRow("位置"),
    家: await entitySceneRect(house.card, { nth: 1 }),
  });

  // H3: the same list → 「庭木」.
  const treeSet = await findSet(tree);
  observe("treeSearch", treeSet.found);
  await capture("import-assets", "tree-store", "H3", `同じ3Dセットで「${tree.search}」を検索 → 「${tree.card}」のカード → 「${tree.card}をシーンへ追加」`, {
    検索欄: setSearch(),
    木のカード: treeSet.card,
    木をシーンへ追加: treeSet.add,
  }, { wait: 3000 });
  observe("treeAdded", await addSet(tree, treeSet.add));
  await selectEntity(tree.card);
  await setVector("位置", tree.rightPosition);
  await settle(1200);
  await capture("import-assets", "tree-transform", "H3", `親の行「${tree.card}」を選び、位置 ${tree.rightPosition.join(" / ")}（家の右）。子は「本体」`, {
    親木の行: entityLine(tree.card),
    子本体の行: entityLine("本体"),
    Transform: transformRows(),
    位置: vectorRow("位置"),
    木: await entitySceneRect(tree.card),
  });

  // H4: right-click the tree parent → 複製, move the copy to the left of the house, name both.
  const menu = await openHierarchyMenu(tree.card);
  const duplicate = menu.getByRole("menuitem", { name: "複製" });
  observe("hierarchyMenu", (await menu.getByRole("menuitem").allInnerTexts()).map((t) => t.replace(/\n/g, " ")));
  await capture("import-assets", "tree-duplicate-menu", "H4", `親の行「${tree.card}」を右クリック → 「複製」`, { 複製: duplicate, メニュー: menu, 木の行: entityLine(tree.card) });
  await duplicate.click();
  await settle(800);
  observe("afterDuplicate", { selectedName: await entityNameField().inputValue(), transform: await readTransform(), hierarchy: await hierarchyOutline() });
  await renameSelectedEntity(tree.left);
  await setVector("位置", tree.leftPosition);
  await selectEntity(tree.card);
  await renameSelectedEntity(tree.right);
  await selectEntity(tree.left);
  await settle(1200);
  await capture("import-assets", "trees-placed", "H4", `複製した木を ${tree.leftPosition.join(" / ")} に置き、「${tree.left}」「${tree.right}」と名前を付けたところ。家の左右に木が立つ`, {
    木左の行: entityLine(tree.left),
    木右の行: entityLine(tree.right),
    Entity名: entityNameField(),
    位置: vectorRow("位置"),
    木右: await entitySceneRect(tree.right, { quiet: [tree.left] }),
    木左: await entitySceneRect(tree.left, { quiet: [tree.right] }),
    家: await entitySceneRect(house.card, { nth: 1, quiet: [tree.left, tree.right] }),
  });
  observe("hierarchyAfterHouseAndTrees", await hierarchyOutline());
  await waitUntilSaved();
}

// The camera for each thing that goes into the room (the fire stays in the house view).
const FURNISH_VIEW = { lamp: "insideLamp", bed: "inside", shelf: "inside" };

/** F 「焚き火と家具を置く」: a fire in the garden, then a bed, a bookshelf and a lamp inside the house. */
async function pageFurnish() {
  console.log("F furnish");
  const added = {};
  let view = null;
  for (const [index, item] of BOOK.furnish.entries()) {
    const step = `F${index + 1}`;
    const where = item.position.join(" / ");
    const wanted = FURNISH_VIEW[item.key];
    if (wanted && wanted !== view) {
      // The furniture goes into the room, so the camera moves in through the door.
      await lookAt(VIEW[wanted], wanted);
      view = wanted;
    }
    const found = await findSet(item);
    await capture("furnish", `${item.key}-store`, step, `アセットストア → 3Dセット → 「${item.search}」で検索 → 「${item.card}」のカード → 「${item.card}をシーンへ追加」`, {
      検索欄: setSearch(),
      カード: found.card,
      シーンへ追加: found.add,
    }, { wait: 3000 });
    const result = await addSet(item, found.add);
    await selectEntity(item.card);
    await setVector("位置", item.position);
    await settle(1200);
    await entityRow(item.card).scrollIntoViewIfNeeded();
    // What is drawn: the model row of the set (the lights and particles only change the light around it).
    const model = item.model ? { name: item.model, nth: 0 } : { name: item.card, nth: 1 };
    const rect = await entitySceneRect(model.name, { nth: model.nth, quiet: movingThings().filter((name) => name !== item.card) });
    await capture("furnish", `${item.key}-placed`, step, item.indoors
      ? `親の行「${item.card}」を選び、位置 ${where}。${item.name}が家の中に入る（玄関の内側から見た視点）`
      : `親の行「${item.card}」を選び、位置 ${where}。${item.name}が家の前の庭に入る`, {
      行: entityLine(item.card, 0),
      位置: vectorRow("位置"),
      シーン内: rect,
    });
    added[item.key] = { ...found.found, ...result, sceneRectFound: Boolean(rect) };
  }
  observe("furnishAdded", added);
  observe("hierarchyAfterFurnish", await hierarchyOutline());
  await lookAt(VIEW.house, "house after the furniture");
  await waitUntilSaved();
}

/** Where the player stands in Play, as 「診断」 shows it: [x, y, z]. */
async function playPosition() {
  await settle(800); // the reading follows the player with a short delay
  const text = await readCamera();
  return { text, at: (text ?? "").split(",").map((value) => Number(value)) };
}

/** Walk forward (W) in short bursts until the player's Z is close to `z`. */
async function walkToZ(z) {
  const trail = [];
  for (let attempt = 0; attempt < 8; attempt += 1) {
    const { text, at } = await playPosition();
    trail.push(text);
    const left = at[2] - z;
    if (!(left > 0.2)) break;
    await walk("w", Math.max(60, Math.min(500, Math.round(left * 200)))); // about 5 m a second
  }
  return trail;
}

/** I: the finished world in Play (from the start, at the door, inside), then the export dialog. */
async function pageFinishCheck() {
  console.log("I finish-check");

  // I3: Play from the starting point, then walk up to the deck and in through the door.
  await startPlay();
  await capture("finish-check", "play-result", "I3", "完成したワールドを開始位置からPlayで見たところ。正面に家、左手前に焚き火", {
    PlayWindow: sceneCanvas(),
    Stop: stopButton(),
    操作の案内: playHint(),
  }, { wait: 1500 });
  const toDeck = await walkToZ(PLAY_STOPS.deck);
  await capture("finish-check", "play-door", "I3", "Wキーで歩いてデッキの上に立ち、開いた扉から家の中をのぞいたところ", { PlayWindow: sceneCanvas(), 操作の案内: playHint() }, { wait: 1200 });
  const toRoom = await walkToZ(PLAY_STOPS.room);
  await capture("finish-check", "play-inside", "I3", "そのままWキーで玄関まで進んだところ。正面に本棚、上に天井の灯り", { PlayWindow: sceneCanvas(), 操作の案内: playHint() }, { wait: 1200 });
  // Turning the view needs a drag. Headless Chromium refuses the mouse capture
  // that the drag asks for, so from here on the violet panel says
  // 「マウスを固定できません…」; a reader's browser shows 「マウス固定中…」 instead.
  await playDrag(PLAY_STOPS.turn, 0);
  observe("playHintAfterDrag", await playHint().getByRole("status").innerText());
  await capture("finish-check", "play-inside-left", "I3", "家の中で視点を左へ向けたところ。ベッド、天井の灯り、本棚が並ぶ（ヘッドレスのブラウザーではマウスを固定できないので、案内の3行目は読者の画面と違う）", { PlayWindow: sceneCanvas(), 操作の案内: playHint() }, { wait: 1200 });
  observe("playWalk", { toDeck, toRoom, turnedBy: PLAY_STOPS.turn, end: (await playPosition()).text });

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

// Where the player stops in Play (Z): on the deck in front of the door, then
// in the doorway (further in, the bookshelf fills the picture). `turn` is the drag (pixels, negative = left) that turns
// the view about a third of a quarter turn towards the bed.
const PLAY_STOPS = { deck: 3.0, room: 1.7, turn: -300 };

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

/** K: pictures of the finished world for the cover and the opening page. */
async function pageBeauty() {
  console.log("K beauty");

  // No grid. The switch is in the side panels, so it is set before the view is
  // enlarged or resized.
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

  // Play first. The violet panel with the controls is part of every Play view;
  // Studio has no switch for it.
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

  // The editing view. The camera is set while the panels are there, then the
  // empty sky is clicked so that nothing is selected: no gizmo and no outline.
  // The small lamp icons of the Point Lights (house, fire, ceiling lamp) are
  // drawn in every editing view; only the recording view leaves them out.

  // K1: landscape, three-quarter view and front view.
  await lookAt(VIEW.wide, "beauty wide");
  observe("beautyNothingSelected", await selectNothing());
  await setEnlarged(true);
  await capture("beauty", "landscape-wide", "K1", "完成した家と庭を斜め前から見たところ（編集画面、シーンだけを広げた表示。グリッドと選択枠なし。Point Lightの小さな目印は残る）", { 画像: sceneCanvas() }, { wait: 1500 });
  await setEnlarged(false);
  await cleanShot("landscape-wide-clean", "16:9", "K1", "同じ視点を「録画」パネルの録画ビュー（編集中の視点、16:9）で表示。グリッド・ギズモ・ライトの目印がない");
  await lookAt(VIEW.front, "beauty front");
  await selectNothing();
  await setEnlarged(true);
  await capture("beauty", "landscape-front", "K1", "完成した家と庭を正面から見たところ（編集画面、シーンだけを広げた表示）", { 画像: sceneCanvas() }, { wait: 1500 });
  await setEnlarged(false);
  await cleanShot("landscape-front-clean", "16:9", "K1", "正面の視点を録画ビュー（編集中の視点、16:9）で表示。グリッド・ギズモ・ライトの目印がない");

  // K2: portrait, for the cover. The view is narrower, so the camera steps back
  // and looks a little higher: sky above, the house, the fire and the lawn below.
  await lookAt(VIEW.cover, "beauty cover");
  await selectNothing();
  await setEnlarged(true);
  await page.setViewportSize(PORTRAIT_VIEWPORT);
  await settle(2500);
  observe("portraitCanvas", await sceneCanvas().boundingBox());
  await capture("beauty", "portrait-house", "K2", "縦長（表紙用）：上に夕焼けの空、中央に家、手前に焚き火と芝生（編集画面、斜め前の視点。Point Lightの小さな目印は残る）", { 画像: sceneCanvas() }, { wait: 1500 });
  await page.setViewportSize(VIEWPORT);
  await settle(2500);
  await setEnlarged(false);
  await cleanShot("portrait-clean", "4:5", "K2", "縦長（表紙用）：同じ視点を録画ビュー（編集中の視点、4:5）で表示。グリッド・ギズモ・ライトの目印がない", PORTRAIT_VIEWPORT);
  await zoomOut(VIEW.coverTall.zoom - VIEW.cover.zoom);
  await rememberView(VIEW.coverTall, "beauty cover tall");
  await cleanShot("portrait-clean-tall", "9:16", "K2", "縦長（表紙用）：同じ向きで少し離れ、録画ビュー（編集中の視点、9:16）で表示。グリッド・ギズモ・ライトの目印がない", PORTRAIT_VIEWPORT);
  await resetRecordingPanel();

  // Put the editor back as the book leaves it.
  await lookAt(VIEW.house, "house at the end");
  await openSceneSettings();
  await inspector().getByRole("checkbox", { name: "グリッドを表示" }).check();
  await closeSceneSettings();
  await waitUntilSaved();
}

// The 「録画」 panel of the scene toolbar can show the scene as a recording
// would see it: 「録画ビューを表示」 with 「編集中の視点」 and without
// 「グリッドやギズモを映す」 draws the editing view with no grid, gizmo, outline
// or light icons, in the chosen aspect ratio (bars fill the rest of the view).
// Nothing is recorded: 「録画を開始」 is never pressed.
const recordingPanelClose = () => page.getByRole("button", { name: "録画パネルを閉じる" });
const recordingButton = () => page.getByRole("button", { name: "録画", exact: true }).first();
const recordingCheckbox = (label) => page.getByRole("checkbox", { name: label, exact: true });
const RECORDING_SWITCHES = ["エディターのパネルを表示", "グリッドやギズモを映す", "REC表示（動画には入りません）"];

async function openRecordingPanel() {
  if (!(await recordingPanelClose().count())) {
    await recordingButton().click();
    await recordingPanelClose().waitFor();
    await settle(400);
  }
}

/**
 * Photograph the current editing view as a clean frame in the recording view.
 * `aspect` is one of the panel's ratios ("16:9", "9:16", "1:1", "4:5"). A
 * failure here is recorded and does not stop the run.
 */
async function cleanShot(name, aspect, step, shows, viewport = VIEWPORT) {
  const notes = { aspect };
  try {
    await openRecordingPanel();
    if (!manifest.observations.recordingPanel) {
      observe("recordingPanel", {
        button: await recordingButton().getAttribute("title"),
        aspects: await page.getByRole("radiogroup", { name: "アスペクト比" }).getByRole("radio").evaluateAll((list) => list.map((b) => `${b.innerText}（${b.title}）${b.getAttribute("aria-checked") === "true" ? " ←" : ""}`)),
        cameras: await page.getByRole("radiogroup", { name: "録画に使うカメラ" }).getByRole("radio").evaluateAll((list) => list.map((b) => `${b.innerText}${b.getAttribute("aria-checked") === "true" ? " ←" : ""}`)),
        switches: Object.fromEntries(await Promise.all(RECORDING_SWITCHES.map(async (label) => [label, await recordingCheckbox(label).isChecked()]))),
      });
    }
    await page.getByRole("radiogroup", { name: "アスペクト比" }).getByRole("radio", { name: aspect, exact: true }).click();
    await page.getByRole("radiogroup", { name: "録画に使うカメラ" }).getByRole("radio", { name: "編集中の視点" }).click();
    for (const label of RECORDING_SWITCHES) await recordingCheckbox(label).uncheck();
    await page.getByRole("button", { name: "録画ビューを表示" }).click();
    await page.getByRole("region", { name: "録画ビュー" }).first().waitFor();
    await recordingPanelClose().click();
    if (viewport !== VIEWPORT) await page.setViewportSize(viewport);
    await settle(2500);
    // The picture keeps its ratio inside the view; the rest is filled with bars.
    const box = await sceneCanvas().boundingBox();
    const [w, h] = aspect.split(":").map(Number);
    const scale = Math.min(box.width / w, box.height / h);
    const frame = [box.x + (box.width - w * scale) / 2, box.y + (box.height - h * scale) / 2, w * scale, h * scale];
    notes.view = box;
    notes.frame = frame;
    await capture("beauty", name, step, shows, { 画像: { rect: frame }, 録画ビュー: sceneCanvas(), 編集表示へ戻る: page.getByRole("button", { name: "編集表示へ戻る" }).first() }, { wait: 1500 });
    notes.captured = true;
  } catch (error) {
    notes.failure = String(error?.message ?? error).slice(0, 600);
    await page.screenshot({ path: path.join(options.out, `failure-${name}.png`) }).catch(() => {});
  }
  // Back to the editing view, whatever happened.
  if (viewport !== VIEWPORT) {
    await page.setViewportSize(VIEWPORT);
    await settle(2500);
  }
  if (await recordingPanelClose().count()) await recordingPanelClose().click();
  const back = page.getByRole("button", { name: "編集表示へ戻る" }).first();
  if (await back.count()) await back.click();
  await page.getByRole("region", { name: "シーン", exact: true }).waitFor();
  await settle(1200);
  observe(`cleanView:${name}`, notes);
}

/**
 * Click the empty sky at the top of the 3D view: the selection is cleared, so
 * no gizmo, outline or highlighted icon is drawn. Returns false (and selects
 * the Light again) if the click landed on something.
 */
async function selectNothing() {
  const box = await sceneCanvas().boundingBox();
  await page.mouse.click(box.x + box.width / 2, box.y + Math.min(120, box.height * 0.16));
  await settle(500);
  await restPointer();
  if (await entityNameField().isVisible().catch(() => false)) {
    await parkSelection();
    return false;
  }
  return true;
}

/** Leave the 「録画」 panel as a new project has it. */
async function resetRecordingPanel() {
  try {
    await openRecordingPanel();
    await page.getByRole("radiogroup", { name: "アスペクト比" }).getByRole("radio", { name: "16:9", exact: true }).click();
    await page.getByRole("radiogroup", { name: "録画に使うカメラ" }).getByRole("radio", { name: "録画用カメラ" }).click();
    await recordingCheckbox(RECORDING_SWITCHES[2]).check();
    await recordingPanelClose().click();
    await settle(400);
  } catch (error) {
    observe("recordingPanelReset", String(error?.message ?? error).slice(0, 300));
  }
}

/** 「このビューだけを広げる」 / 「パネルを戻す」 at the left of the scene toolbar. */
async function setEnlarged(on) {
  await sceneView().getByRole("button", { name: on ? "このビューだけを広げる" : "パネルを戻す" }).click();
  await settle(1500);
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
  await pageImportAssets();
  await pageFurnish();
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
