import { readdir, readFile } from "node:fs/promises";
import { join } from "node:path";
import { findProblems } from "./output-rules.ts";

const entries = await readdir("dist", { recursive: true, withFileTypes: true });
const files = await Promise.all(
  entries
    .filter((entry) => entry.isFile())
    .map(async (entry) => {
      const path = join(entry.parentPath, entry.name);
      return { path, content: await readFile(path, "utf8") };
    }),
);

const problems = findProblems({
  files,
  apiKey: process.env.LINEAR_API_KEY,
  allowSample: process.env.SAMPLE_MILESTONES === "true",
});

if (problems.length > 0) {
  console.error(["The built site has:", ...problems].join("\n"));
  process.exitCode = 1;
}
