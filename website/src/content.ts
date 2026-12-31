export type SiteLink = { label: string; href: string };

export const address = new URL("https://nojcc.github.io/chain-yanker/");

const repository = "https://github.com/nojcc/chain-yanker";
const decompilation = "https://github.com/LucasPicoli/god-hand-decomp";

export const logoWords = ["Chain", "Yanker"] as const;

export const site = {
  name: logoWords.join(" "),
  title: "Chain Yanker: an unfinished port of God Hand",
  description:
    "An unfinished native port of God Hand (PlayStation 2), built on the matching decompilation. The game can't be played with it yet.",
};

export const intro = {
  summary: "Chain Yanker is a WIP native port of God Hand.",
  state: "The game can't be played with it yet.",
};

export const howItWorks = {
  heading: "How it works",
  beforeLink: "The game's own code comes from ",
  link: { label: "god-hand-decomp", href: decompilation },
  afterLink:
    ", a matching decompilation. Other than a few functions that were handwritten assembly, which the port translates, the decompilation rewrites the game's code in C and C++. The original machine code was made for the PlayStation 2's processor, but C and C++ can be compiled for modern platforms, which makes a native port possible.",
};

export const milestonesHeading = "Milestones";

export const requirements = {
  heading: "What you'll need",
  items: [
    "Your own copy of God Hand. The project contains no game files. The build instructions say which version.",
    "A Mac with Apple Silicon, the first supported platform.",
  ],
};

export const links: { heading: string; items: SiteLink[] } = {
  heading: "Links",
  items: [
    { label: "Chain Yanker on GitHub", href: repository },
    {
      label: "Build instructions",
      href: `${repository}/blob/main/docs/BUILDING.md`,
    },
    { label: "Documentation", href: `${repository}#documentation` },
    {
      label: "The decompilation: god-hand-decomp",
      href: decompilation,
    },
  ],
};

export const footer = {
  beforeLicense: "Chain Yanker's own code is under the ",
  license: {
    label: "MIT License",
    href: `${repository}/blob/main/LICENSE`,
  },
  afterLicense:
    ". The logo's font is not: all rights reserved. The license gives no rights to God Hand, which belongs to Capcom.",
  unofficial:
    "This is an unofficial fan project with no connection to Capcom or Sony.",
};

export const notFound = {
  text: "This page doesn't exist.",
  linkLabel: "Go to the Chain Yanker page",
};
