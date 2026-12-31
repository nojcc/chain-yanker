import { resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { chromium } from "@playwright/test";

const logoOnly = `
  body { display: grid; place-content: center; height: 100vh; padding: 0 }
  .logo ~ *, footer { display: none }
`;

const letterOnly = `
  body { background: var(--color-surface) }
  .logo { padding: 5vw 0 0; font-size: 95vw }
  .logo > span + span { display: none }
`;

const images = [
  { name: "social", width: 1200, height: 630, isIcon: false },
  { name: "favicon", width: 96, height: 96, isIcon: true },
  { name: "apple-touch-icon", width: 180, height: 180, isIcon: true },
];

const browser = await chromium.launch();
for (const { name, width, height, isIcon } of images) {
  const page = await browser.newPage({ viewport: { width, height } });
  await page.goto(pathToFileURL(resolve("dist/index.html")).href);
  await page.addStyleTag({ content: logoOnly });
  if (isIcon) {
    await page.addStyleTag({ content: letterOnly });
    await page
      .locator(".logo > span")
      .first()
      .evaluate((word) => {
        word.textContent = word.textContent.charAt(0);
      });
  }
  await page.screenshot({ path: `public/${name}.png` });
}
await browser.close();
