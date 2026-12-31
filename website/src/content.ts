export type SiteLink = { label: string; href: string };

export type LinkedSentence = {
  beforeLink: string;
  link: SiteLink;
  afterLink: string;
};

export const address = new URL("https://nojcc.github.io/chain-yanker/");

const repository = "https://github.com/nojcc/chain-yanker";
const buildInstructions = `${repository}/blob/main/docs/BUILDING.md`;
const decompilation = "https://github.com/LucasPicoli/god-hand-decomp";

export const logoWords = ["Chain", "Yanker"] as const;

export const site = {
  name: logoWords.join(" "),
  title: "Chain Yanker: a WIP port of God Hand",
  description:
    "A WIP native port of God Hand (PlayStation 2), built on the matching decompilation.",
};

export const intro = "Chain Yanker is a WIP native port of God Hand.";

export const howItWorks = {
  heading: "How it works",
  text: {
    beforeLink: "The game's own code comes from ",
    link: { label: "god-hand-decomp", href: decompilation },
    afterLink:
      ", a matching decompilation. Other than a few functions that were handwritten assembly, which the port translates, the decompilation rewrites the game's code in C and C++. The original machine code was made for the PlayStation 2's processor, but C and C++ can be compiled for modern platforms, which makes a native port possible.",
  },
};

export const milestonesHeading = "Milestones";

export const requirements = {
  heading: "What you'll need",
  game: {
    beforeLink:
      "Your own copy of God Hand. The project contains no game files. The ",
    link: { label: "build instructions", href: buildInstructions },
    afterLink: " say which version.",
  },
  computer: "A Mac with Apple Silicon, the first supported platform.",
};

export const links: { heading: string; items: SiteLink[] } = {
  heading: "Links",
  items: [
    { label: "Source code", href: repository },
    { label: "Build instructions", href: buildInstructions },
    { label: "Documentation", href: `${repository}#documentation` },
    { label: "Decompilation", href: decompilation },
  ],
};

export const footer = {
  license: {
    beforeLink: "Chain Yanker's own code is under the ",
    link: { label: "MIT License", href: `${repository}/blob/main/LICENSE` },
    afterLink:
      ". The logo's font is not: all rights reserved. The license gives no rights to God Hand, which belongs to Capcom.",
  },
  unofficial:
    "This is an unofficial fan project with no connection to Capcom or Sony.",
};

export const notFound = {
  text: "This page doesn't exist.",
  linkLabel: "Go to the Chain Yanker page",
};
