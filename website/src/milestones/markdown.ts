import { z } from "astro/zod";
import { marked } from "marked";

const plainPart = z.object({
  type: z.enum(["text", "escape", "codespan"]),
  text: z.string(),
});

const nestedPart = z.object({
  type: z.enum(["em", "strong"]),
  get tokens() {
    return z.array(inlinePart);
  },
});

const inlinePart = z.discriminatedUnion("type", [plainPart, nestedPart]);

export type InlinePart = z.infer<typeof inlinePart>;

const paragraphs = z
  .array(
    z.object({ type: z.literal("paragraph"), tokens: z.array(inlinePart) }),
  )
  .max(1);

export function parseMarkdown(source: string): InlinePart[] {
  return paragraphs
    .parse(marked.lexer(source.trim()))
    .flatMap(({ tokens }) => tokens);
}
