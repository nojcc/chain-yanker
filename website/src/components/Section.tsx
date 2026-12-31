import type { ReactNode } from "react";

type Props = { heading: string; children: ReactNode };

export function Section({ heading, children }: Props) {
  return (
    <section className="mt-16">
      <h2 className="mb-4 text-heading font-heavy">{heading}</h2>
      {children}
    </section>
  );
}
