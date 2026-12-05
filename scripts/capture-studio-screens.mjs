#!/usr/bin/env node
// Capture the XRift Studio screens used by the beginner book
// "はじめてのXRift Studio" from the live browser editor.
//
// The script starts from a fresh browser profile, follows the book page by
// page (examples/first-xrift-manuscript.txt) and saves one full-screen PNG per
// documented state as <out>/<group>/<name>.png, using the same group and file
// names as resources/assets/xrift-studio/. It also writes
// <out>/capture-manifest.json with the Studio version, the browser, and the
// device-pixel rectangle of every element a book crop points at, so crops can
// be re-aligned when the UI moves.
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
//                       pressed in Play (default 3 × 250 ms, stops at the bench)
//   CAPTURE_PLAY_CLICK=1  click the Play view before walking (needs --headed,
//                       headless Chromium refuses the mouse capture)
//
// Rules this script keeps:
// - Real application state only: no mocked data, no DOM edits, no injected CSS.
// - Assets come from the in-app asset store, as the book describes.
// - It never signs in, never types an API key and never presses an upload or
//   publish button. The publish dialog is photographed with the key field empty.

import { createRequire } from "node:module";
import { mkdirSync, writeFileSync, copyFileSync } from "node:fs";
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
  projectName: "my-first-seaside",
  boxColor: "#e8a1b5",
  sign: { name: "うさぎの看板", position: [2, 1.1, 0], rotation: [0, 0, 0], scale: [2, 2, 1] },
  sphere: { position: [2, 1, 0] },
  box: { position: [-2, 1, 0], scale: [2, 1, 1], rotation: [0, 90, 0] },
  sky: { search: "High Cirrus", card: /High Cirrus/ },
  terrain: { card: "島", grass: "草なし", surface: "草地と土" },
  brush: { radius: 12, blend: 1, height: 4, softness: 0, centerX: 0, centerZ: 20 },
  sea: { position: [0, 1, 0], rotation: [-90, 0, 0], scale: [500, 500, 1], shader: "南国の浅い入り江" },
  light: { rotation: [-45.8, -57.3, 0], intensity: 2.4, color: "#fff7ed" },
  bench: { search: "ベンチ", card: "ベンチ", position: [0, 4, 25], rotationY: 180, scale: [1.4, 1.4, 1.4] },
  tree: { search: "木", card: "木", left: "木（左）", right: "木（右）", scale: [1.4, 1.4, 1.4] },
  treeLeftPosition: [-5, 4, 21],
  treeRightPosition: [5, 4, 21],
  spawn: { position: [0, 4.1, 18], rotation: [0, 180, 0] },
  // The wide reference picture on the placement page was taken from further
  // back than the spawn point the book ends with. The spawn point is moved
  // there for that one picture and then set to the book value.
  referenceSpawnZ: 11,
  worldTitle: "海辺の小さな休憩所",
  worldDescription: "空と海を眺めながら、木とベンチのそばで休める小さな島です。",
};

// Each group keeps the viewport of its original captures so the crop
// rectangles recorded in resources/technical-book/*.json stay meaningful.
const DEVICE_SCALE_FACTOR = 1.5;
const VIEWPORTS = {
  "operation-guide": { width: 1600, height: 1100 },
  "beginner-review": { width: 1600, height: 1100 },
  "transparent-textures": { width: 1440, height: 1000 },
};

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

const manifest = {
  studioUrl: options.url,
  studio: await detectStudioVersion(options.url),
  capturedAt: new Date().toISOString(),
  deviceScaleFactor: DEVICE_SCALE_FACTOR,
  method:
    "Playwright Chromium, fresh browser context, live browser editor. Real application state; assets from the in-app asset store; no sign-in, no API key, no upload.",
  browser: null,
  captures: [],
  observations: {},
};
console.log(`Studio ${manifest.studio.version ?? "(unknown version)"} at ${options.url}`);

const browser = await chromium.launch({ headless: !options.headed, args: options.chromiumArgs });
// A new context is a new profile: no saved projects, no account, no history.
const context = await browser.newContext({
  viewport: VIEWPORTS["operation-guide"],
  deviceScaleFactor: DEVICE_SCALE_FACTOR,
  locale: "ja-JP",
  timezoneId: "Asia/Tokyo",
});
const page = await context.newPage();
page.on("pageerror", (error) => console.log(`  [pageerror] ${String(error).slice(0, 200)}`));

const settle = (ms = 600) => page.waitForTimeout(ms);
const escapeRegExp = (text) => text.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");

const banner = () => page.getByRole("banner");
const hierarchy = () => page.getByRole("tree", { name: "シーンのEntity階層" });
const inspector = () => page.getByRole("complementary", { name: "Inspector" });
const assetsPanel = () => page.getByRole("region", { name: "Assets" });
// The scene region is renamed "Play Window" while Play is running.
const sceneView = () => page.getByRole("region", { name: /^(シーン|Play Window)$/ });
const statusBarText = async () =>
  (await page.getByRole("contentinfo").getByRole("status").innerText().catch(() => "")).trim();

/** The Hierarchy row button of an Entity. `nth` picks among equal names. */
const entityRow = (name, nth = 0) =>
  hierarchy().getByRole("button", { name: new RegExp(`^${escapeRegExp(name)}、`) }).nth(nth);

/** One X/Y/Z box of a Transform row ("位置" | "回転" | "大きさ"), label included. */
const vectorField = (group, axis) =>
  inspector().getByRole("spinbutton", { name: `${group} ${axis}`, exact: true }).locator("xpath=..");
const vectorRow = (group) => [vectorField(group, "X"), vectorField(group, "Z")];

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

async function selectEntity(name, nth = 0) {
  await entityRow(name, nth).click();
  await settle(300);
}

async function renameSelectedEntity(name) {
  const field = inspector().getByRole("textbox", { name: "Entity名" });
  await field.fill(name);
  await field.press("Enter");
  await settle(300);
}

/** Leave the F-key focus view if it is active. */
async function clearFocus() {
  const release = sceneView().getByRole("button", { name: "解除", exact: true });
  if (await release.count()) {
    await release.click();
    await settle(600);
  }
}

/** Select an Entity and press F, as the book does to move the view to it. */
async function focusEntity(name, nth = 0) {
  await clearFocus();
  await selectEntity(name, nth);
  await page.keyboard.press("f");
  await settle(1800);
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

async function deleteEntity(name, nth = 0) {
  const menu = await openHierarchyMenu(name, nth);
  await menu.getByRole("menuitem", { name: "削除" }).click();
  await settle(500);
}

/** 「素材を追加」 in the top bar. */
async function openAddMenu() {
  await banner().getByRole("button", { name: "素材を追加", exact: true }).click();
  const menu = page.getByRole("menu", { name: "素材を追加", exact: true });
  await menu.waitFor();
  return menu;
}

/** 「素材を追加」→「Entityを作成」→「基本形状」, left open. */
async function openPrimitiveMenu() {
  const menu = await openAddMenu();
  await menu.getByRole("button", { name: "Entityを作成", exact: true }).click();
  await menu.getByRole("button", { name: /^基本形状/ }).click();
  await settle(300);
  return menu;
}

const store = () => page.getByRole("dialog", { name: "アセットストア" });

/** 「素材を追加」→「アセットストア」, then a category in the left column. */
async function openStore(category) {
  if (!(await store().count())) {
    const menu = await openAddMenu();
    await menu.getByRole("menuitem", { name: "アセットストア" }).click();
    await store().waitFor();
  }
  await store()
    .getByRole("navigation", { name: "素材と機能" })
    .getByRole("button", { name: new RegExp(`^${escapeRegExp(category)}`) })
    .click();
  await settle(1200);
}

async function closeStore() {
  if (await store().count()) {
    await store().getByRole("button", { name: "「アセットストア」を閉じる" }).click();
    await store().waitFor({ state: "detached" });
  }
}

/** A card of the 3Dセット list whose title is exactly `title`. */
const setCard = (title) =>
  store()
    .getByRole("region", { name: "3Dセット一覧" })
    .getByRole("button")
    .filter({ has: page.getByRole("paragraph").filter({ hasText: new RegExp(`^${escapeRegExp(title)}$`) }) });

/** Store thumbnails are drawn lazily; wait for the one that will be shown. */
async function waitForThumbnail(card) {
  await card.getByText("表示待ち").waitFor({ state: "detached", timeout: 30_000 }).catch(() => {});
}

async function useViewport(group) {
  const wanted = VIEWPORTS[group];
  const current = page.viewportSize();
  if (current.width !== wanted.width || current.height !== wanted.height) {
    await page.setViewportSize(wanted);
    await settle(1200);
  }
}

// ---------------------------------------------------------------------------
// Capturing
// ---------------------------------------------------------------------------

async function unionBox(target) {
  const locators = Array.isArray(target) ? target : [target];
  let union = null;
  for (const locator of locators) {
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

/**
 * Save <out>/<group>/<name>.png.
 *
 * `targets` maps a label to the element (or elements) a book crop points at;
 * their rectangles are stored in device pixels of the saved image as
 * [x, y, width, height]. With `element`, only that element is photographed
 * (the two store pictures of the transparent-textures group were taken so).
 */
async function capture(group, name, targets = {}, { element = null, wait = 700 } = {}) {
  await useViewport(group);
  await settle(wait);
  const file = path.join(options.out, group, `${name}.png`);
  mkdirSync(path.dirname(file), { recursive: true });
  let origin = { x: 0, y: 0 };
  if (element) {
    const box = await element.boundingBox();
    origin = { x: box.x, y: box.y };
    await element.screenshot({ path: file });
  } else {
    await page.screenshot({ path: file });
  }
  const recorded = {};
  for (const [label, target] of Object.entries(targets)) {
    const box = await unionBox(target);
    recorded[label] = box
      ? [box.x0 - origin.x, box.y0 - origin.y, box.x1 - box.x0, box.y1 - box.y0].map(
          (value) => Math.round(value * DEVICE_SCALE_FACTOR * 100) / 100,
        )
      : null;
  }
  const viewport = page.viewportSize();
  manifest.captures.push({
    group,
    name,
    file: path.relative(options.out, file),
    viewport: [viewport.width, viewport.height],
    deviceScaleFactor: DEVICE_SCALE_FACTOR,
    elementOnly: Boolean(element),
    statusBar: await statusBarText(),
    targets: recorded,
  });
  console.log(`  captured ${group}/${name}.png`);
  return file;
}

function observe(key, value) {
  manifest.observations[key] = value;
  console.log(`  [observed] ${key}: ${JSON.stringify(value)}`);
}

// ---------------------------------------------------------------------------
// The book, page by page
// ---------------------------------------------------------------------------

/** p4 「制作を始める」: project list, the two creation dialogs, the editor. */
async function pageNewProject() {
  console.log("p4 new project");
  await page.goto(options.url, { waitUntil: "networkidle" });
  const create = page.getByRole("button", { name: /新規プロジェクト/ });
  await create.waitFor();
  await capture("operation-guide", "project-library", { create }, { wait: 1500 });

  await create.click();
  const world = page.getByRole("button", { name: /ワールドを作る/ });
  await world.waitFor();
  await capture("operation-guide", "create-choice", { world });

  await world.click();
  const name = page.getByRole("textbox", { name: "プロジェクト名" });
  await name.fill(BOOK.projectName);
  const open = page.getByRole("button", { name: "作成して開く" });
  await capture("operation-guide", "create-name", { name, create: open });

  await open.click();
  await hierarchy().waitFor();
  await settle(5000); // first WebGL frame, default materials and thumbnails
  await waitUntilSaved();
  observe("startingEntities", (await hierarchy().getByRole("treeitem").allInnerTexts()).map((t) => t.split("\n")[0]));
}

/** p5 「画面の構成と各部の役割」: Box selected and focused, four regions visible. */
async function pageEditorLayout() {
  console.log("p5 editor layout");
  await focusEntity("Box");
  await capture(
    "operation-guide",
    "editor-baseline",
    {
      "1 ヒエラルキー": page.getByRole("complementary", { name: "Hierarchy" }),
      "2 シーン": sceneView(),
      "3 インスペクター": inspector(),
      "4 アセット": assetsPanel(),
      Play: sceneView().getByRole("button", { name: "Play", exact: true }),
    },
    { wait: 1200 },
  );
}

/** p6 「色と画像を設定する」: pink Box, rabbit image from the store, sign plane. */
async function pageMaterialColor() {
  console.log("p6 colour and image");
  await useViewport("transparent-textures");

  // Step 1: Unlit view, Box → Mesh Renderer palette → Box Material → Base Color.
  await page.getByRole("combobox", { name: "シーン表示モード" }).selectOption({ label: "Unlit" });
  await focusEntity("Box");
  await inspector().getByRole("button", { name: "割り当て中のマテリアルをInspectorで開く" }).click();
  const baseColor = inspector().getByRole("textbox", { name: /^RGB/ });
  await baseColor.fill(BOOK.boxColor);
  await settle(1000);
  await capture("transparent-textures", "box-pink-full", {
    color: baseColor,
    colorRow: baseColor.locator("xpath=.."),
    scene: sceneView().locator("canvas").first(),
  });

  // Step 2: アセットストア → 3Dと演出 → 透過画像 → 「うさぎ」 → プロジェクトに追加.
  await openStore("透過画像");
  await store().getByRole("textbox", { name: "透過画像を検索" }).fill("うさぎ");
  const rabbitCard = store().locator("[data-catalog-card]");
  await rabbitCard.click();
  const detail = store().getByLabel("選択したアセットの詳細");
  await detail.getByRole("img", { name: "うさぎのプレビュー" }).waitFor();
  await settle(1500);
  const provider = store().getByRole("navigation", { name: "素材と機能" }).getByRole("button", { name: /^透過画像/ });
  const addRabbit = detail.getByRole("button", { name: "プロジェクトに追加", exact: true });
  await capture("transparent-textures", "rabbit-store-full", { provider, card: rabbitCard }, { element: store() });
  await addRabbit.scrollIntoViewIfNeeded();
  await capture(
    "transparent-textures",
    "rabbit-store-add-full",
    { provider, card: rabbitCard, add: addRabbit },
    { element: store() },
  );
  await addRabbit.click();
  await detail.getByRole("status").filter({ hasText: "追加しました" }).waitFor({ timeout: 60_000 });
  await closeStore();

  // Step 3: a Plane named うさぎの看板 with the book's transform.
  const shapes = await openPrimitiveMenu();
  await shapes.getByRole("menuitem", { name: "Plane", exact: true }).click();
  await settle(800);
  await renameSelectedEntity(BOOK.sign.name);
  await setVector("位置", BOOK.sign.position);
  await setVector("回転", BOOK.sign.rotation);
  await setVector("大きさ", BOOK.sign.scale);

  // Step 4: assign the 「うさぎ」 material and press F.
  const material = inspector().getByRole("combobox", { name: "Defaultのマテリアル" });
  await material.selectOption({ label: "うさぎ" });
  await focusEntity(BOOK.sign.name);
  await capture(
    "transparent-textures",
    "rabbit-assigned-full",
    {
      transform: [vectorField("位置", "X"), vectorField("大きさ", "Z")],
      position: vectorRow("位置"),
      material,
      scene: sceneView().locator("canvas").first(),
    },
    { wait: 1500 },
  );
  await clearFocus();
  await useViewport("operation-guide");
}

/** p7 「形と配置を調整する」: Sphere, position, scale/rotation, duplicate, tidy up. */
async function pageShapes() {
  console.log("p7 shapes");
  await useViewport("operation-guide");

  // Step 1: remove the sign, then 素材を追加 → Entityを作成 → 基本形状 → Sphere.
  await deleteEntity(BOOK.sign.name);
  await focusEntity("Box");
  const shapes = await openPrimitiveMenu();
  const sphereItem = shapes.getByRole("menuitem", { name: "Sphere", exact: true });
  await capture("operation-guide", "sphere-menu", { sphere: sphereItem, menu: shapes });
  await sphereItem.click();
  await settle(800);
  await clearFocus();

  // Step 2: position X:2 / Y:1 / Z:0.
  await selectEntity("Sphere");
  await setVector("位置", BOOK.sphere.position);
  observe("sphereDefaultMaterial", await selectedMaterialName());
  await capture("operation-guide", "sphere-position", {
    x: vectorField("位置", "X"),
    y: vectorField("位置", "Y"),
    z: vectorField("位置", "Z"),
  });

  // Step 3: Box. Unlock the scale chain if it is locked, then type the values.
  await selectEntity("Box");
  const scaleLock = inspector().getByRole("button", { name: /^Scale比率/ });
  observe("boxScaleLockInitiallyLocked", (await scaleLock.getAttribute("aria-pressed")) === "true");
  if ((await scaleLock.getAttribute("aria-pressed")) === "true") await scaleLock.click();
  await setVector("位置", BOOK.box.position);
  await setVector("大きさ", BOOK.box.scale);
  await setVector("回転", BOOK.box.rotation);
  await capture("operation-guide", "box-transform", {
    位置: vectorRow("位置"),
    回転: vectorRow("回転"),
    大きさ: vectorRow("大きさ"),
    scaleLock,
  });

  // Step 4: right-click the Box row → 複製, move the copy to X 0.
  const menu = await openHierarchyMenu("Box");
  const duplicate = menu.getByRole("menuitem", { name: "複製" });
  await capture("operation-guide", "duplicate-menu", { duplicate, menu });
  await duplicate.click();
  await settle(800);
  await setVector("位置", [0, null, null]);
  await capture("operation-guide", "duplicate-result", {
    複製したBox: entityRow("Box", 1),
    hierarchy: hierarchy(),
  });

  // Tidy up: only Plane, Light and SpawnPoint stay.
  await deleteEntity("Box", 1);
  await deleteEntity("Sphere");
  await deleteEntity("Box");
  observe("entitiesAfterPractice", (await hierarchy().getByRole("treeitem").allInnerTexts()).map((t) => t.split("\n")[0]));
}

async function selectedMaterialName() {
  return inspector()
    .getByRole("combobox", { name: /のマテリアル$/ })
    .first()
    .evaluate((select) => select.selectedOptions[0]?.textContent ?? null);
}

/** p8 「空と地形を作る」: sky shader, island terrain, surface, flat area. */
async function pageSkyTerrain() {
  console.log("p8 sky and terrain");
  await page.getByRole("combobox", { name: "シーン表示モード" }).selectOption({ label: "シーン" });

  // Step 1: Skybox Shader → High Cirrus · 高層の巻雲 → Skyboxに設定.
  await openStore("Skybox Shader");
  await store().getByRole("textbox", { name: "Skybox Shaderを検索" }).fill(BOOK.sky.search);
  const skyCard = store().getByRole("region", { name: "Skybox Shader一覧" }).getByRole("button", { name: BOOK.sky.card });
  await skyCard.click();
  await settle(3000); // the preview is rendered by the shader itself
  await capture("operation-guide", "sky-selected", { card: skyCard });
  const setAfterAdd = store().getByRole("checkbox", { name: /追加後にSkyboxへ設定/ });
  const applySky = store().getByRole("button", { name: "Skyboxに設定", exact: true });
  await applySky.scrollIntoViewIfNeeded();
  observe("skyCheckboxCheckedByDefault", await setAfterAdd.isChecked());
  await setAfterAdd.check();
  await capture("operation-guide", "sky-apply", { check: setAfterAdd, add: applySky });
  await applySky.click();
  await settle(3000);
  observe("storeOpenAfterSky", (await store().count()) > 0);

  // Step 2: Terrain → 島 → 草なし → 島をシーンへ追加.
  await openStore("Terrain");
  const island = store().getByRole("region", { name: "地形プリセット一覧" }).getByRole("button", { name: new RegExp(`^${BOOK.terrain.card}`) });
  await island.click();
  await store().getByRole("combobox", { name: /^草のセット/ }).selectOption({ label: BOOK.terrain.grass });
  const addIsland = store().getByRole("button", { name: `${BOOK.terrain.card}をシーンへ追加` });
  await capture("operation-guide", "terrain-add", { card: island, add: addIsland }, { wait: 2500 });
  await addIsland.click();
  await entityRow(BOOK.terrain.card).waitFor({ timeout: 60_000 });
  await settle(3000);
  observe("storeOpenAfterTerrain", (await store().count()) > 0);
  await closeStore();

  // Step 3: 島 → Terrain 「表面」 → 草地と土 → この地形へ適用.
  await selectEntity(BOOK.terrain.card);
  observe("terrainTransform", await readTransform());
  const modes = inspector().getByRole("group", { name: "地形の編集モード" });
  await modes.getByRole("button", { name: "表面" }).click();
  const preset = inspector().getByRole("combobox", { name: "表面のプリセット" });
  await preset.selectOption({ label: BOOK.terrain.surface });
  const applySurface = inspector().getByRole("button", { name: "この地形へ適用" });
  await applySurface.scrollIntoViewIfNeeded();
  await capture("operation-guide", "terrain-surface", {
    preset,
    apply: applySurface,
    表面: modes.getByRole("button", { name: "表面" }),
  });
  await applySurface.click();
  await settle(3000);

  // Step 4: 形 → 高さを揃える, the brush values, then one numeric application.
  await modes.getByRole("button", { name: "形" }).click();
  await inspector().getByRole("group", { name: "ブラシの種類" }).getByRole("button", { name: "高さを揃える" }).click();
  await setNumber("半径", BOOK.brush.radius);
  await setNumber("なじませる量", BOOK.brush.blend);
  await setNumber("目標の高さ", BOOK.brush.height);
  const softness = inspector().getByRole("slider", { name: "ブラシの柔らかさ" });
  await softness.fill(String(BOOK.brush.softness));
  await inspector().getByText("数値の位置へ1回適用").click();
  await setNumber("中心X", BOOK.brush.centerX);
  await setNumber("中心Z", BOOK.brush.centerZ);
  const applyBrush = inspector().getByRole("button", { name: "この位置へ適用" });
  await applyBrush.scrollIntoViewIfNeeded();
  // Photographed right after the single application, like the book's picture
  // (the pressed button keeps its focus ring).
  await applyBrush.click();
  await settle(1500);
  await capture("beginner-review", "fresh-terrain-brush", {
    radius: inspector().getByRole("spinbutton", { name: "半径", exact: true }),
    strength: inspector().getByRole("spinbutton", { name: "なじませる量", exact: true }),
    height: inspector().getByRole("spinbutton", { name: "目標の高さ", exact: true }),
    softness,
    x: inspector().getByRole("spinbutton", { name: "中心X", exact: true }),
    z: inspector().getByRole("spinbutton", { name: "中心Z", exact: true }),
    apply: applyBrush,
  });
  // Leave the terrain brush so later clicks in the scene do not paint.
  const endEditing = inspector().getByRole("button", { name: "シーン編集を終了" });
  if (await endEditing.count()) await endEditing.click();
}

async function readTransform() {
  const read = async (group) =>
    Promise.all(["X", "Y", "Z"].map((axis) => inspector().getByRole("spinbutton", { name: `${group} ${axis}`, exact: true }).inputValue()));
  return { position: await read("位置"), rotation: await read("回転"), scale: await read("大きさ") };
}

/** p9 「海と光を設定する」: the first Plane becomes the sea, the Light is aimed. */
async function pageSeaLight() {
  console.log("p9 sea and light");

  // Step 1: the starting Plane → position / rotation / scale.
  await selectEntity("Plane");
  await setVector("位置", BOOK.sea.position);
  await setVector("回転", BOOK.sea.rotation);
  await setVector("大きさ", BOOK.sea.scale);
  await capture("operation-guide", "water-plane-transform", {
    x: vectorField("位置", "X"),
    y: vectorField("位置", "Y"),
    z: vectorField("位置", "Z"),
    rotation: vectorField("回転", "X"),
    scale: vectorField("大きさ", "X"),
  });

  // Step 2: Water Shader → 南国の浅い入り江 → add, assign, remove the collider.
  await openStore("Water Shader");
  const waterCard = store().getByRole("region", { name: "Water Shader一覧" }).getByRole("button", { name: new RegExp(BOOK.sea.shader) });
  await waterCard.scrollIntoViewIfNeeded();
  await waterCard.click();
  await settle(3000);
  const addWater = store().getByRole("button", { name: `${BOOK.sea.shader}をマテリアルへ追加` });
  await capture("operation-guide", "water-selected", { card: waterCard, add: addWater });
  await addWater.click();
  await settle(3000);
  observe("storeOpenAfterWater", (await store().count()) > 0);
  await closeStore();

  await selectEntity("Plane");
  const material = inspector().getByRole("combobox", { name: "Defaultのマテリアル" });
  const waterOption = (await material.locator("option").allInnerTexts()).find((text) => text.includes(BOOK.sea.shader));
  observe("waterMaterialName", waterOption);
  await material.selectOption({ label: waterOption });
  await settle(800);
  // 「頂点変位」 lives in the material's own Inspector; look at it, then come back to the Plane.
  await inspector().getByRole("button", { name: "割り当て中のマテリアルをInspectorで開く" }).click();
  await settle(800);
  observe(
    "waterVertexDisplacement",
    await inspector().getByRole("spinbutton", { name: /^頂点変位/ }).inputValue({ timeout: 3000 }).catch(() => null),
  );
  await selectEntity("Plane");
  const removeCollider = inspector().getByRole("button", { name: "外す", exact: true });
  await removeCollider.click();
  await settle(800);
  await capture(
    "operation-guide",
    "water-assigned",
    { material, remove: removeCollider, collision: inspector().getByText("Collision", { exact: true }) },
    { wait: 1500 },
  );

  // Steps 3 and 4: the starting Light → rotation, intensity, colour.
  await selectEntity("Light");
  observe("lightType", await inspector().getByRole("combobox", { name: /^Light Type/ }).evaluate((s) => s.selectedOptions[0].textContent));
  observe("lightRotationBeforeEdit", (await readTransform()).rotation);
  await setVector("回転", BOOK.light.rotation);
  await capture("operation-guide", "light-rotation", {
    x: vectorField("回転", "X"),
    y: vectorField("回転", "Y"),
    z: vectorField("回転", "Z"),
  });
  const intensity = inspector().getByRole("spinbutton", { name: "Intensity（強さ）", exact: true });
  const color = inspector().locator('input[type="color"]').first();
  observe("lightDefaults", { intensity: await intensity.inputValue(), color: await color.inputValue() });
  await setNumber("Intensity（強さ）", BOOK.light.intensity);
  await color.fill(BOOK.light.color);
  await capture("operation-guide", "light-color", { color, intensity });
}

/** p10–11 「ストアのベンチと木を配置する」: bench, tree, duplicate, parent transforms. */
async function pageModels() {
  console.log("p10 models");

  // Step 1: 3Dセット → 「ベンチ」 → ベンチをシーンへ追加.
  await openStore("3Dセット");
  const search = store().getByRole("textbox", { name: "3Dセットを検索" });
  await search.fill(BOOK.bench.search);
  await settle(800);
  const benchCard = setCard(BOOK.bench.card);
  await benchCard.click();
  await waitForThumbnail(benchCard);
  const addBench = store().getByRole("button", { name: `${BOOK.bench.card}をシーンへ追加` });
  observe("benchSearchResultCount", await store().getByRole("region", { name: "3Dセット一覧" }).getByRole("status").innerText());
  await capture(
    "beginner-review",
    "fresh-bench-store",
    {
      category: store().getByRole("navigation", { name: "素材と機能" }).getByRole("button", { name: /^3Dセット/ }),
      ベンチを検索: search,
      card: benchCard,
      add: addBench,
    },
    { wait: 3000 },
  );
  await addBench.click();
  await entityRow(BOOK.bench.card).waitFor({ timeout: 60_000 });
  await settle(2500);
  // v1.0.16 kept the store open here; record what this version does.
  observe("storeOpenAfterBench", (await store().count()) > 0);

  // Step 2: the same list → 「木」 → 木をシーンへ追加.
  await openStore("3Dセット");
  await store().getByRole("textbox", { name: "3Dセットを検索" }).fill(BOOK.tree.search);
  await settle(800);
  const treeCard = setCard(BOOK.tree.card);
  await treeCard.click();
  await waitForThumbnail(treeCard);
  const addTree = store().getByRole("button", { name: `${BOOK.tree.card}をシーンへ追加` });
  observe("treeSearchResultCount", await store().getByRole("region", { name: "3Dセット一覧" }).getByRole("status").innerText());
  await capture("beginner-review", "fresh-tree-store", { 木のカード: treeCard, add: addTree }, { wait: 3000 });
  await addTree.click();
  await entityRow(BOOK.tree.card).waitFor({ timeout: 60_000 });
  await settle(2500);
  observe("storeOpenAfterTree", (await store().count()) > 0);
  await closeStore();

  // Step 3: name the tree parent 木（左）, duplicate it, name the copy 木（右）.
  await selectEntity(BOOK.tree.card);
  await renameSelectedEntity(BOOK.tree.left);
  const menu = await openHierarchyMenu(BOOK.tree.left);
  const duplicate = menu.getByRole("menuitem", { name: "複製" });
  await capture("beginner-review", "fresh-tree-duplicate", { duplicate, menu });
  await duplicate.click();
  await settle(800);
  await renameSelectedEntity(BOOK.tree.right);
  observe("hierarchyAfterModels", (await hierarchy().getByRole("treeitem").allInnerTexts()).map((t) => t.split("\n")[0]));

  // Step 4 and p11: parent scale 1.4, bench Y rotation 180°, positions from the table.
  await selectEntity(BOOK.bench.card);
  await setVector("大きさ", BOOK.bench.scale);
  await setVector("回転", [null, BOOK.bench.rotationY, null]);
  await setVector("位置", BOOK.bench.position);
  await capture("beginner-review", "fresh-bench-transform", {
    x: vectorField("位置", "X"),
    y: vectorField("位置", "Y"),
    z: vectorField("位置", "Z"),
    rotation: vectorField("回転", "Y"),
    scale: vectorField("大きさ", "X"),
  });
  await selectEntity(BOOK.tree.left);
  await setVector("大きさ", BOOK.tree.scale);
  await setVector("位置", BOOK.treeLeftPosition);
  await selectEntity(BOOK.tree.right);
  await setVector("大きさ", BOOK.tree.scale);
  await setVector("位置", BOOK.treeRightPosition);
}

async function startPlay() {
  await sceneView().getByRole("button", { name: "Play", exact: true }).click();
  await page.getByRole("region", { name: "Play Window" }).waitFor();
  await settle(6000); // physics world, sky and water need a few frames
}

async function stopPlay() {
  await page.keyboard.press("Escape"); // the book: "Escでマウスを解放し"
  await settle(500);
  await sceneView().getByRole("button", { name: "Stop", exact: true }).click();
  await page.getByRole("region", { name: "シーン", exact: true }).waitFor();
  await settle(1500);
}

/** p12 「床と開始位置を確認して歩く」: collider, spawn point, Play, walk, Stop. */
async function pageWalk() {
  console.log("p12 walk");

  // Step 1: 島 → Mesh Renderer → Collision shows Mesh Collider.
  await selectEntity(BOOK.terrain.card);
  const collisionLabel = inspector().getByText("Collision", { exact: true });
  const collisionValue = collisionLabel.locator("xpath=following-sibling::*[1]");
  observe("terrainCollision", await collisionValue.innerText().catch(() => null));
  await capture("operation-guide", "terrain-collision", { collision: collisionValue, label: collisionLabel });

  // The wide reference picture (bench between the two trees), from further back.
  await selectEntity("SpawnPoint");
  await setVector("位置", [BOOK.spawn.position[0], BOOK.spawn.position[1], BOOK.referenceSpawnZ]);
  await setVector("回転", BOOK.spawn.rotation);
  await startPlay();
  await capture("beginner-review", "fresh-reference", { scene: sceneView().locator("canvas").first() }, { wait: 1500 });
  await stopPlay();

  // Step 2: SpawnPoint → position 0 / 4.1 / 18, rotation 0° / 180° / 0°.
  await focusEntity(BOOK.bench.card);
  await selectEntity("SpawnPoint");
  await setVector("位置", BOOK.spawn.position);
  await setVector("回転", BOOK.spawn.rotation);
  await capture("beginner-review", "fresh-spawn", {
    x: vectorField("位置", "X"),
    y: vectorField("位置", "Y"),
    z: vectorField("位置", "Z"),
    rotation: vectorField("回転", "Y"),
  });
  await waitUntilSaved();

  // Step 3: Play, then walk to the bench with W.
  // The book also says to click the scene first so the mouse is captured. Headless Chromium
  // refuses pointer lock, and the refused click replaces the hint in the Play view with an
  // error message and selects whatever was under the cursor. Walking works without the lock,
  // so the click is left out unless CAPTURE_PLAY_CLICK=1 (use it together with --headed).
  await startPlay();
  const stop = sceneView().getByRole("button", { name: "Stop", exact: true });
  const canvas = sceneView().locator("canvas").first();
  await capture("beginner-review", "fresh-play-start", { scene: canvas, stop }, { wait: 1500 });
  if (process.env.CAPTURE_PLAY_CLICK === "1") {
    const box = await canvas.boundingBox();
    await page.mouse.click(box.x + box.width / 2, box.y + box.height * 0.3);
    await settle(500);
  }
  observe("playPointerLocked", await page.evaluate(() => Boolean(document.pointerLockElement)));
  for (let step = 0; step < WALK_BURSTS; step += 1) {
    await page.keyboard.down("w");
    await settle(WALK_BURST_MILLISECONDS);
    await page.keyboard.up("w");
    await settle(1000);
  }
  observe("playHint", await sceneView().getByRole("status").innerText().catch(() => null));
  await capture("operation-guide", "play-current", { stop, ベンチまで歩いて確認: canvas });

  // Step 4: Esc releases the mouse, Stop returns to editing.
  await stopPlay();
}

// W is tapped in short bursts so the player stops just in front of the bench, 7 m ahead of
// the spawn point (three bursts of 250 ms cover about 5 m).
const WALK_BURSTS = Number(process.env.CAPTURE_WALK_BURSTS ?? 3);
const WALK_BURST_MILLISECONDS = Number(process.env.CAPTURE_WALK_MS ?? 250);

/** Scroll the Inspector with the mouse wheel until `target` starts at CSS pixel `top`. */
async function wheelInspectorTo(target, top) {
  const panel = await inspector().boundingBox();
  for (let attempt = 0; attempt < 4; attempt += 1) {
    const box = await target.boundingBox();
    if (Math.abs(box.y - top) < 1) break;
    await page.mouse.move(panel.x + panel.width / 2, panel.y + panel.height / 2);
    await page.mouse.wheel(0, box.y - top);
    await settle(400);
  }
  await page.mouse.move(panel.x + panel.width / 2, panel.y + 12); // leave no hover state behind
}

/** p14 「作品を紹介して公開する」: publication fields and the publish dialog. */
async function pagePublish() {
  console.log("p14 publish (dialog only, nothing is uploaded)");

  // The finished scene with the bench in view: saved state and the publish button.
  await focusEntity(BOOK.bench.card);
  await waitUntilSaved();
  await capture(
    "operation-guide",
    "bench-view-current",
    {
      ブラウザに保存済み: banner().getByRole("status"),
      XRiftへ公開: banner().getByRole("button", { name: "XRiftへ公開" }),
    },
    { wait: 1500 },
  );

  // Step 1: the gear at the bottom left → シーン設定 → 公開情報.
  // (The button is renamed 「シーン設定を閉じる」 while the settings are open.)
  const gear = page.getByRole("button", { name: /^シーン設定を(開く|閉じる)$/ });
  await gear.click();
  const title = inspector().getByRole("textbox", { name: "ワールド名" });
  const description = inspector().getByRole("textbox", { name: "説明" });
  observe("publicationDefaults", { title: await title.inputValue(), description: await description.inputValue() });
  await title.fill(BOOK.worldTitle);
  await title.press("Tab");
  await description.fill(BOOK.worldDescription);
  await description.press("Tab");
  observe("sceneSettingsHeadings", await inspector().getByRole("heading").allInnerTexts());
  // Same framing as the book: the 公開情報 fields sit directly under the breadcrumb row.
  await wheelInspectorTo(title, 151);
  await capture("operation-guide", "publication-metadata", {
    settings: gear,
    title,
    description,
    heading: inspector().getByRole("heading", { name: "公開情報" }),
  });
  await waitUntilSaved();
  await inspector().getByRole("button", { name: /へ戻る$/ }).click();

  // Step 2: XRiftへ公開 → シーンから撮影. Steps 3 and 4 are only photographed:
  // the API key field stays empty and the upload button is never pressed.
  await banner().getByRole("button", { name: "XRiftへ公開" }).click();
  const dialog = page.getByRole("dialog", { name: "XRiftへ公開" });
  await dialog.waitFor();
  observe("publishTarget", await dialog.getByRole("region", { name: "公開する作品" }).innerText());
  const shoot = dialog.getByRole("button", { name: "シーンから撮影" });
  await shoot.click();
  await dialog.getByRole("img").first().waitFor({ timeout: 30_000 });
  await settle(1500);
  observe("publishDialogButtons", await dialog.getByRole("button").allInnerTexts());
  const key = dialog.getByRole("textbox", { name: "XRift APIキー" });
  if ((await key.inputValue()) !== "") throw new Error("The API key field must stay empty");
  const targets = {
    capture: shoot,
    settings: dialog.getByRole("link", { name: "設定画面で取得" }),
    key,
    upload: dialog.getByRole("button", { name: "ワールドをアップロード" }),
    dialog,
  };
  const overview = await capture("operation-guide", "publish-browser-overview", targets);
  // The book uses the same state for both file names.
  copyFileSync(overview, path.join(options.out, "operation-guide", "publish-browser-controls.png"));
  manifest.captures.push({ ...manifest.captures.at(-1), name: "publish-browser-controls", file: "operation-guide/publish-browser-controls.png" });
  console.log("  captured operation-guide/publish-browser-controls.png (same state)");
  await dialog.getByRole("button", { name: "閉じる" }).click();
  await waitUntilSaved();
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
  await pageMaterialColor();
  await pageShapes();
  await pageSkyTerrain();
  await pageSeaLight();
  await pageModels();
  await pageWalk();
  await pagePublish();
  console.log(`Done: ${manifest.captures.length} captures in ${options.out}`);
} catch (error) {
  console.error(`FAILED: ${error?.stack ?? error}`);
  mkdirSync(options.out, { recursive: true });
  await page.screenshot({ path: path.join(options.out, "failure.png") }).catch(() => {});
  process.exitCode = 1;
} finally {
  mkdirSync(options.out, { recursive: true });
  writeFileSync(path.join(options.out, "capture-manifest.json"), `${JSON.stringify(manifest, null, 2)}\n`);
  await context.close();
  await browser.close();
}
