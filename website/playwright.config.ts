import { defineConfig } from "@playwright/test";
import { address } from "./src/content.ts";

const preview = new URL(address.pathname, "http://localhost:4321").href;

export default defineConfig({
  testDir: "tests/site",
  fullyParallel: true,
  forbidOnly: Boolean(process.env.CI),
  use: { baseURL: preview },
  projects: (["chromium", "firefox", "webkit"] as const).map((browserName) => ({
    name: browserName,
    use: { browserName },
  })),
  webServer: { command: "astro preview", url: preview },
});
