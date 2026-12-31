import AxeBuilder from "@axe-core/playwright";
import { expect, test } from "@playwright/test";
import {
  footer,
  howItWorks,
  intro,
  links,
  milestonesHeading,
  notFound,
  requirements,
  site,
} from "../../src/content.ts";
import { loadMilestones } from "../../src/milestones/load.ts";
import { statusLabels } from "../../src/milestones/status.ts";

const missingPage = "missing";
const linkedSentences = [howItWorks.text, requirements.game, footer.license];

test.describe("without JavaScript", () => {
  test.use({ javaScriptEnabled: false });

  test("the page has all its text", async ({ page }) => {
    await page.goto("");
    await expect(page).toHaveTitle(site.title);
    for (const text of [
      intro,
      ...linkedSentences.map(
        ({ beforeLink, link, afterLink }) =>
          beforeLink + link.label + afterLink,
      ),
      requirements.computer,
    ]) {
      await expect(page.getByText(text)).toBeVisible();
    }
    await expect(page.getByRole("heading", { level: 2 })).toHaveText([
      howItWorks.heading,
      milestonesHeading,
      requirements.heading,
      links.heading,
    ]);
    for (const { label, href } of [
      ...linkedSentences.map(({ link }) => link),
      ...links.items,
    ]) {
      await expect(
        page.getByRole("link", { name: label, exact: true }),
      ).toHaveAttribute("href", href);
    }
  });

  test("the milestones are in order, each with its status", async ({
    page,
  }) => {
    const milestones = await loadMilestones({
      useSample: true,
      apiKey: undefined,
    });
    await page.goto("");
    const items = page
      .getByRole("listitem")
      .filter({ has: page.getByRole("heading") });
    await expect(items.getByRole("heading")).toHaveText(
      milestones.map(({ name }) => name),
    );
    await expect(items.locator("p:first-child")).toHaveText(
      milestones.map(({ status }) => statusLabels[status]),
    );
  });

  test("a wrong address leads back to the page", async ({ page }) => {
    const response = await page.goto(missingPage);
    expect(response?.status()).toBe(404);
    await expect(page.getByText(notFound.text)).toBeVisible();
    await page.getByRole("link", { name: notFound.linkLabel }).click();
    await expect(page.getByText(intro)).toBeVisible();
  });
});

for (const path of ["", missingPage]) {
  test(`"/${path}" is accessible`, async ({ page }) => {
    await page.goto(path);
    const { violations } = await new AxeBuilder({ page }).analyze();
    expect(violations).toEqual([]);
    await expect(page.getByRole("heading", { level: 1 })).toHaveAccessibleName(
      site.name,
    );
  });

  test(`"/${path}" fits a narrow phone`, async ({ page }) => {
    await page.setViewportSize({ width: 320, height: 640 });
    await page.goto(path);
    const width = await page.evaluate(
      () => document.documentElement.scrollWidth,
    );
    expect(width).toBe(320);
  });
}

test("the page asks no other site for anything", async ({ page, baseURL }) => {
  const addresses: string[] = [];
  page.on("request", (request) => addresses.push(request.url()));
  await page.goto("", { waitUntil: "networkidle" });
  const elsewhere = addresses.filter(
    (address) =>
      !address.startsWith(baseURL ?? "") && !address.startsWith("data:"),
  );
  expect(elsewhere).toEqual([]);
});
