import type { LinkedSentence } from "../content.ts";
import { TextLink } from "./TextLink.tsx";

type Props = LinkedSentence & { isCode?: boolean };

export function LinkedText({
  beforeLink,
  link,
  afterLink,
  isCode = false,
}: Props) {
  return (
    <>
      {beforeLink}
      <TextLink {...link} isCode={isCode} />
      {afterLink}
    </>
  );
}
