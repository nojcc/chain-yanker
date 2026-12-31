import { notFound } from "../content.ts";
import { Logo } from "./Logo.tsx";
import { PageColumn } from "./PageColumn.tsx";
import { TextLink } from "./TextLink.tsx";

type Props = { home: string };

export function NotFoundPage({ home }: Props) {
  return (
    <PageColumn>
      <a href={home} className="block">
        <Logo />
      </a>
      <p className="text-lead font-heavy">{notFound.text}</p>
      <p className="mt-4">
        <TextLink label={notFound.linkLabel} href={home} />
      </p>
    </PageColumn>
  );
}
