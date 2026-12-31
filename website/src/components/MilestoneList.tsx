import type { Milestone } from "../milestones/load.ts";
import { MilestoneItem } from "./MilestoneItem.tsx";

type Props = { milestones: Milestone[] };

export function MilestoneList({ milestones }: Props) {
  return (
    <ol
      role="list"
      className="divide-y divide-line border border-line bg-surface"
    >
      {milestones.map((milestone) => (
        <MilestoneItem key={milestone.name} milestone={milestone} />
      ))}
    </ol>
  );
}
