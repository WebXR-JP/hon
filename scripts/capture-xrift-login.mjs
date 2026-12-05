#!/usr/bin/env node
// Photograph the public XRift login and registration forms for p13 of
// 「はじめてのXRift Studio」. It never types anything and never signs in.
//
//   cd <xrift-studio checkout>          (Playwright is resolved from here)
//   node <hon>/scripts/capture-xrift-login.mjs <output of capture-studio-screens.mjs>
//
// Writes <out>/xrift-login/login.png, register.png and rects.json (device pixels).
import { createRequire } from "node:module";
import fs from "node:fs";
import path from "node:path";

const { chromium } = createRequire(path.join(process.cwd(), "package.json"))("@playwright/test");
const out = path.join(process.argv[2], "xrift-login");
fs.mkdirSync(out, { recursive: true });
const SCALE = 2;
const browser = await chromium.launch();
const page = await browser.newPage({ viewport: { width: 1200, height: 900 }, deviceScaleFactor: SCALE, locale: "ja-JP" });
await page.goto("https://app.xrift.net/login", { waitUntil: "networkidle" });
await page.waitForTimeout(1500);

const rect = async (locator) => {
  const b = await locator.first().boundingBox();
  return [b.x, b.y, b.width, b.height].map((v) => Math.round(v * SCALE));
};
const tabs = async () => ({
  ログインタブ: await rect(page.locator('button[type="button"]', { hasText: "ログイン" })),
  新規登録タブ: await rect(page.locator('button[type="button"]', { hasText: "新規登録" })),
  メールアドレス: await rect(page.locator('input[type="email"]')),
  パスワード: await rect(page.locator('input[type="password"]')),
});

await page.screenshot({ path: path.join(out, "login.png") });
const login = { ...(await tabs()), ログインボタン: await rect(page.locator('button[type="submit"]', { hasText: /^ログイン$/ })) };
await page.locator('button[type="button"]', { hasText: "新規登録" }).click();
await page.waitForTimeout(800);
await page.screenshot({ path: path.join(out, "register.png") });
const register = { ...(await tabs()), 表示名: await rect(page.locator('input[type="text"]')), 新規登録ボタン: await rect(page.locator('button[type="submit"]', { hasText: /^新規登録$/ })) };
fs.writeFileSync(path.join(out, "rects.json"), JSON.stringify({ url: page.url(), capturedAt: new Date().toISOString(), pixels: [1200 * SCALE, 900 * SCALE], login, register }, null, 1));
await browser.close();
