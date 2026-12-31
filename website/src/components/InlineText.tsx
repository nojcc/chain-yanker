import type { InlinePart } from "../milestones/markdown.ts";
import { Code } from "./Code.tsx";

type Props = { parts: InlinePart[] };

export function InlineText({ parts }: Props) {
  return parts.map((part, index) => <Part key={index} part={part} />);
}

function Part({ part }: { part: InlinePart }) {
  switch (part.type) {
    case "text":
    case "escape":
      return part.text;
    case "codespan":
      return <Code>{part.text}</Code>;
    case "em":
      return (
        <em>
          <InlineText parts={part.tokens} />
        </em>
      );
    case "strong":
      return (
        <strong>
          <InlineText parts={part.tokens} />
        </strong>
      );
    default:
      throw new Error("Unknown part", { cause: part satisfies never });
  }
}
