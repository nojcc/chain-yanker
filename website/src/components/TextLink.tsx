import type { SiteLink } from "../content.ts";

export function TextLink({ label, href }: SiteLink) {
  return (
    <a
      href={href}
      className="text-accent underline underline-offset-2 hover:decoration-2"
    >
      {label}
    </a>
  );
}
