import { defineConfig } from "@playwright/test";
import { address } from "./src/content.ts";

const preview = new URL(address.pathname, "http://localhost:4322");

export default defineConfig({
  testDir: "tests/site",
  fullyParallel: true,
  forbidOnly: Boolean(process.env.CI),
  use: { baseURL: preview.href },
  projects: (["chromium", "firefox", "webkit"] as const).map((browserName) => ({
    name: browserName,
    use: { browserName },
  })),
  webServer: {
    command: `astro preview --port ${preview.port}`,
    url: preview.href,
  },
});
