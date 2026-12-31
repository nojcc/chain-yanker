import { expect, test } from "vitest";
import { findProblems } from "../../scripts/output-rules.ts";
import { intro, site } from "../../src/content.ts";
import { sampleMarker } from "../../src/milestones/sample.ts";

const apiKey = "made-up/key";
const path = "index.html";

function problemsIn(content: string, file = path) {
  return findProblems({
    files: [{ path: file, content }],
    apiKey,
    allowSample: false,
  });
}

test("accepts the site's own text", () => {
  expect(
    problemsIn(
      `<title>${site.title}</title><style>a{width:50%}</style><p class="to-50%">${intro.summary}</p>`,
    ),
  ).toEqual([]);
});

test.each([
  apiKey,
  encodeURIComponent(apiKey),
  Buffer.from(apiKey).toString("base64"),
  "lin_api_other",
])("finds the key as %j without repeating it", (secret) => {
  expect(problemsIn(`a${secret}b`, "styles.css")).toEqual([
    "styles.css: the Linear key",
  ]);
});

test.each([
  ["a year", "Out in 2031"],
  ["a date", "Out on 3/4/31"],
  ["a day of a month", "Out on March 3"],
  ["a day of a month", "Out on 3rd March"],
  ["a percentage", "40% done"],
  ["a percentage", "40 percent done"],
  ["a version number", "Version 1.2"],
  ["a version number", "Now at v2"],
  ["a function count", "300 matched functions"],
  ["a ticket number", "See NOJ-1"],
  ["a word that goes out of date", "Coming soon"],
])("finds %s in %j", (problem, text) => {
  expect(problemsIn(`<p>${text}</p>`)).toEqual([
    `${path}: ${problem} in "${text}"`,
  ]);
  expect(problemsIn(`<meta content="${text}">`)).toHaveLength(1);
});

test.each([
  ["a script", "<script>"],
  ["a script preload", '<link rel="modulepreload">'],
  ["a component that runs in the browser", "<astro-island>"],
])("finds %s", (problem, markup) => {
  expect(problemsIn(markup)).toEqual([`${path}: ${problem}`]);
});

test("finds a JavaScript file", () => {
  expect(problemsIn("", "client.js")).toEqual(["client.js: a JavaScript file"]);
});

test("finds made-up milestones unless they are allowed", () => {
  const files = [{ path, content: sampleMarker }];
  expect(findProblems({ files, apiKey, allowSample: false })).toEqual([
    `${path}: made-up milestones`,
  ]);
  expect(findProblems({ files, apiKey, allowSample: true })).toEqual([]);
});
