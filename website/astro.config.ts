import react from "@astrojs/react";
import tailwindcss from "@tailwindcss/vite";
import { defineConfig, envField } from "astro/config";
import { address } from "./src/content.ts";

export default defineConfig({
  site: address.origin,
  base: address.pathname,
  build: { inlineStylesheets: "always" },
  devToolbar: { enabled: false },
  integrations: [react()],
  vite: { plugins: [tailwindcss()] },
  env: {
    schema: {
      LINEAR_API_KEY: envField.string({
        context: "server",
        access: "secret",
        optional: true,
      }),
      SAMPLE_MILESTONES: envField.boolean({
        context: "server",
        access: "public",
        default: false,
      }),
    },
  },
});
