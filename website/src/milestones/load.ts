import { fetchMilestones } from "./linear.ts";
import { parseMarkdown, type InlinePart } from "./markdown.ts";
import { sampleMilestones } from "./sample.ts";
import type { LinearMilestone } from "./schema.ts";
import type { MilestoneStatus } from "./status.ts";

export type Milestone = {
  name: string;
  description: InlinePart[];
  status: MilestoneStatus;
};

type Options = { useSample: boolean; apiKey: string | undefined };

export async function loadMilestones({
  useSample,
  apiKey,
}: Options): Promise<Milestone[]> {
  const milestones = useSample
    ? sampleMilestones
    : await fetchMilestones(apiKey);
  const ordered = milestones.toSorted((a, b) => a.sortOrder - b.sortOrder);
  const current = ordered.find(({ status }) => status !== "done");

  return ordered.map((milestone) => ({
    name: milestone.name,
    description: parseDescription(milestone),
    status:
      milestone.status === "done"
        ? "done"
        : milestone === current
          ? "inProgress"
          : "notDone",
  }));
}

function parseDescription({ name, description }: LinearMilestone) {
  try {
    return parseMarkdown(description ?? "");
  } catch (cause) {
    throw new Error(`"${name}" has Markdown that the page can't show`, {
      cause,
    });
  }
}
