import { sampleMarker } from "../src/milestones/sample.ts";

type BuiltFile = { path: string; content: string };

type Options = {
  files: BuiltFile[];
  apiKey: string | undefined;
  allowSample: boolean;
};

const month =
  "(?:jan(?:uary)?|feb(?:ruary)?|mar(?:ch)?|apr(?:il)?|may|june?|july?|aug(?:ust)?|sept?(?:ember)?|oct(?:ober)?|nov(?:ember)?|dec(?:ember)?)";

const textRules = {
  "a year": /\b(?:19|20)\d{2}\b/,
  "a date": /\b\d{1,2}([/.-])\d{1,2}\1\d{2,4}\b/,
  "a day of a month": new RegExp(
    `\\b${month}\\.? \\d|\\d(?:st|nd|rd|th)? ${month}\\b`,
    "i",
  ),
  "a percentage": /%|\bper ?cent/i,
  "a version number": /\bv\d|\b\d+\.\d/i,
  "a function count": /\d (?:\w+ )?functions?\b/i,
  "a ticket number": /\bNOJ-\d/i,
  "a word that goes out of date": /\b(?:recently|soon|latest|last updated)\b/i,
};

const markupRules = {
  "a script": /<script/i,
  "a script preload": /modulepreload|as="?script/i,
  "a component that runs in the browser": /<astro-island/i,
};

export function findProblems({ files, apiKey, allowSample }: Options) {
  const secrets = ["lin_api_", ...(apiKey ? encodedForms(apiKey) : [])];

  return files.flatMap(({ path, content }) => {
    const found = [
      ...(secrets.some((secret) => content.includes(secret))
        ? ["the Linear key"]
        : []),
      ...(/\.m?js$/.test(path) ? ["a JavaScript file"] : []),
      ...(!allowSample && content.includes(sampleMarker)
        ? ["made-up milestones"]
        : []),
      ...(path.endsWith(".html") ? pageProblems(content) : []),
    ];
    return found.map((problem) => `${path}: ${problem}`);
  });
}

function encodedForms(apiKey: string) {
  return [
    apiKey,
    encodeURIComponent(apiKey),
    Buffer.from(apiKey).toString("base64"),
  ];
}

function pageProblems(html: string) {
  const markup = Object.entries(markupRules)
    .filter(([, pattern]) => pattern.test(html))
    .map(([problem]) => problem);
  const pieces = html
    .replace(/<style[\s\S]*?<\/style>|\sclass="[^"]*"/g, "")
    .split(/[<>]/);
  const text = Object.entries(textRules).flatMap(([problem, pattern]) =>
    pieces
      .filter((piece) => pattern.test(piece))
      .map((piece) => `${problem} in "${piece.trim()}"`),
  );
  return [...markup, ...text];
}
