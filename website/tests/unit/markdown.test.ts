import { expect, test } from "vitest";
import { parseMarkdown } from "../../src/milestones/markdown.ts";

test("splits text into the parts that the page can show", () => {
  expect(parseMarkdown("Run `a & b`, *then **stop***\\.\n")).toEqual([
    { type: "text", text: "Run " },
    { type: "codespan", text: "a & b" },
    { type: "text", text: ", " },
    {
      type: "em",
      tokens: [
        { type: "text", text: "then " },
        { type: "strong", tokens: [{ type: "text", text: "stop" }] },
      ],
    },
    { type: "escape", text: "." },
  ]);
});

test("accepts an empty description", () => {
  expect(parseMarkdown("")).toEqual([]);
});

test.each([
  "[link](https://example.com)",
  "https://example.com",
  "![image](https://example.com/a.png)",
  "<b>markup</b>",
  "text with <script>alert(1)</script>",
  "~~deleted~~",
  "# Heading",
  "- item",
  "> quote",
  "```\ncode\n```",
  "One paragraph.\n\nAnother one.",
])("rejects %j", (source) => {
  expect(() => parseMarkdown(source)).toThrow();
});
