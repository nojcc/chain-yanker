import type { Milestone } from "../milestones/load.ts";
import { InlineText } from "./InlineText.tsx";
import { StatusLabel } from "./StatusLabel.tsx";

type Props = { milestone: Milestone };

export function MilestoneItem({ milestone }: Props) {
  const { name, description, status } = milestone;
  return (
    <li className="flex flex-col gap-1 p-4 wide:flex-row wide:items-baseline">
      <StatusLabel status={status} />
      <div>
        <h3 className="font-bold">{name}</h3>
        {description.length > 0 && (
          <p className="mt-1 text-muted">
            <InlineText parts={description} />
          </p>
        )}
      </div>
    </li>
  );
}
