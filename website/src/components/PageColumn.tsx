import type { ReactNode } from "react";
import { footer } from "../content.ts";
import { LinkedText } from "./LinkedText.tsx";

type Props = { children: ReactNode };

export function PageColumn({ children }: Props) {
  return (
    <div className="mx-auto max-w-page">
      <main>{children}</main>
      <footer className="mt-16 border-t border-line py-6 text-small text-muted">
        <p>
          <LinkedText {...footer.license} />
        </p>
        <p className="mt-2">{footer.unofficial}</p>
      </footer>
    </div>
  );
}
