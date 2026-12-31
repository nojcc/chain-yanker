import type { SiteLink } from "../content.ts";
import { Code } from "./Code.tsx";

type Props = SiteLink & { isCode?: boolean };

export function TextLink({ label, href, isCode = false }: Props) {
  return (
    <a
      href={href}
      className="text-accent underline underline-offset-2 hover:decoration-2"
    >
      {isCode ? <Code>{label}</Code> : label}
    </a>
  );
}
