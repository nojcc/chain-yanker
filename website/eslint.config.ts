import type { Rule } from "eslint";
import astro from "eslint-plugin-astro";
import { defineConfig, globalIgnores } from "eslint/config";
import tseslint from "typescript-eslint";

const noComments: Rule.RuleModule = {
  create: (context) => ({
    Program() {
      for (const { loc } of context.sourceCode.getAllComments()) {
        if (loc) context.report({ loc, message: "Remove this comment." });
      }
    },
  }),
};

export default defineConfig(
  globalIgnores([".astro/", "dist/", "playwright-report/", "test-results/"]),
  tseslint.configs.strictTypeChecked,
  tseslint.configs.stylisticTypeChecked,
  astro.configs.recommended,
  {
    languageOptions: { parserOptions: { projectService: true } },
    plugins: { local: { rules: { "no-comments": noComments } } },
    rules: {
      "local/no-comments": "error",
      "no-restricted-syntax": [
        "error",
        {
          selector: "JSXAttribute[name.name='dangerouslySetInnerHTML']",
          message: "Render text instead of HTML.",
        },
        {
          selector: "JSXAttribute[name.namespace.name='client']",
          message: "Components are rendered only when the site is built.",
        },
      ],
      "@typescript-eslint/consistent-type-definitions": ["error", "type"],
      "@typescript-eslint/restrict-template-expressions": [
        "error",
        { allowNumber: true },
      ],
      "@typescript-eslint/switch-exhaustiveness-check": "error",
    },
  },
  {
    files: ["**/*.astro"],
    extends: [tseslint.configs.disableTypeChecked],
    rules: {
      "astro/no-set-html-directive": "error",
      "@typescript-eslint/switch-exhaustiveness-check": "off",
    },
  },
);
