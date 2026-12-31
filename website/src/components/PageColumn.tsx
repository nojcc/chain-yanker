import type { ReactNode } from "react";
import { footer } from "../content.ts";
import { TextLink } from "./TextLink.tsx";

type Props = { children: ReactNode };

export function PageColumn({ children }: Props) {
  return (
    <div className="mx-auto max-w-page">
      <main>{children}</main>
      <footer className="mt-16 border-t border-line py-6 text-small text-muted">
        <p>
          {footer.beforeLicense}
          <TextLink {...footer.license} />
          {footer.afterLicense}
        </p>
        <p className="mt-2">{footer.unofficial}</p>
      </footer>
    </div>
  );
}
