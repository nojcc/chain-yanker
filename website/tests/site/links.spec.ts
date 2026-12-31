import { expect, test } from "@playwright/test";
import { address } from "../../src/content.ts";

test.describe.configure({ retries: 2 });

test("every link, icon and image answers", async ({
  page,
  request,
  baseURL,
}) => {
  await page.goto("");
  const targets = await page
    .locator("a[href], link[href], meta[property='og:image']")
    .evaluateAll((elements) =>
      elements.map(
        (element) =>
          new URL(
            element.getAttribute("href") ??
              element.getAttribute("content") ??
              "",
            document.baseURI,
          ).href,
      ),
    );
  expect(targets.length).toBeGreaterThan(0);

  for (const target of new Set(targets)) {
    const local = target.replace(address.href, baseURL ?? "");
    await expect(await request.get(local)).toBeOK();
  }
});
