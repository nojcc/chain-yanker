import {
  howItWorks,
  intro,
  links,
  milestonesHeading,
  requirements,
} from "../content.ts";
import type { Milestone } from "../milestones/load.ts";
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
      <div className="space-y-2 text-center text-lead text-balance">
        <p>{intro.summary}</p>
        <p className="font-heavy">{intro.state}</p>
      </div>
      <Section heading={howItWorks.heading}>
        <p>
          {howItWorks.beforeLink}
          <TextLink {...howItWorks.link} isCode />
          {howItWorks.afterLink}
        </p>
      </Section>
      <Section heading={milestonesHeading}>
        <MilestoneList milestones={milestones} />
      </Section>
      <Section heading={requirements.heading}>
        <ul className="list-disc space-y-2 pl-6">
          {requirements.items.map((item) => (
            <li key={item}>{item}</li>
          ))}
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
