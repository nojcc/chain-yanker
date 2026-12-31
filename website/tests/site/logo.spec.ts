import { resolve } from "node:path";
import { pathToFileURL } from "node:url";
import { expect, test, type Page } from "@playwright/test";

const specimen = pathToFileURL(resolve("spec/specimen.html")).href;

const sameSurroundings = `
  html, body { background: #ffffff }
  body * { visibility: hidden }
  h1 { position: fixed; inset: 0 0 auto }
  h1, h1 * { visibility: visible !important }
`;

async function pictureOfLogo(page: Page, address: string) {
  await page.goto(address);
  await page.addStyleTag({ content: sameSurroundings });
  await page.evaluate(() => document.fonts.ready);
  return page.locator("h1").screenshot();
}

for (const deviceScaleFactor of [1, 2]) {
  test.describe(`at ${deviceScaleFactor}x`, () => {
    test.use({ deviceScaleFactor });

    for (const width of [320, 390, 768, 1280, 1920]) {
      test(`the logo is the specimen's at ${width} px`, async ({
        page,
      }, testInfo) => {
        await page.setViewportSize({ width, height: 900 });
        const expected = await pictureOfLogo(page, specimen);
        const actual = await pictureOfLogo(page, "");

        await page.setContent(
          [expected, actual]
            .map(
              (picture) =>
                `<img width="49%" src="data:image/png;base64,${picture.toString("base64")}">`,
            )
            .join(" "),
        );
        await page.screenshot({
          path: testInfo.outputPath("side-by-side.png"),
          fullPage: true,
        });
        expect(actual.equals(expected)).toBe(true);
      });
    }
  });
}
