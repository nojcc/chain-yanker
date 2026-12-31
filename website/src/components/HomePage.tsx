import {
  howItWorks,
  intro,
  links,
  milestonesHeading,
  requirements,
} from "../content.ts";
import type { Milestone } from "../milestones/load.ts";
import { LinkedText } from "./LinkedText.tsx";
import { Logo } from "./Logo.tsx";
import { MilestoneList } from "./MilestoneList.tsx";
import { PageColumn } from "./PageColumn.tsx";
import { Section } from "./Section.tsx";
import { TextLink } from "./TextLink.tsx";

type Props = { milestones: Milestone[] };

export function HomePage({ milestones }: Props) {
  return (
    <PageColumn>
      <Logo />
      <p className="text-center text-lead text-balance">{intro}</p>
      <Section heading={howItWorks.heading}>
        <p>
          <LinkedText {...howItWorks.text} isCode />
        </p>
      </Section>
      <Section heading={milestonesHeading}>
        <MilestoneList milestones={milestones} />
      </Section>
      <Section heading={requirements.heading}>
        <ul className="list-disc space-y-2 pl-6">
          <li>
            <LinkedText {...requirements.game} />
          </li>
          <li>{requirements.computer}</li>
        </ul>
      </Section>
      <Section heading={links.heading}>
        <ul role="list" className="space-y-2">
          {links.items.map((link) => (
            <li key={link.href}>
              <TextLink {...link} />
            </li>
          ))}
        </ul>
      </Section>
    </PageColumn>
  );
}
