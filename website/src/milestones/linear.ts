import { z } from "astro/zod";
import { linearAnswer, type LinearMilestone } from "./schema.ts";

const projectId = "0d06d800-0a80-403a-b510-abc24725adae";

export const milestonesQuery = `
  query Milestones($projectId: String!) {
    project(id: $projectId) {
      projectMilestones(first: 50) {
        nodes { name description status sortOrder }
        pageInfo { hasNextPage }
      }
    }
  }
`;

export async function fetchMilestones(
  apiKey: string | undefined,
): Promise<LinearMilestone[]> {
  if (!apiKey) throw new Error("LINEAR_API_KEY is not set");

  const response = await fetch("https://api.linear.app/graphql", {
    method: "POST",
    headers: { "Content-Type": "application/json", Authorization: apiKey },
    body: JSON.stringify({ query: milestonesQuery, variables: { projectId } }),
    signal: AbortSignal.timeout(10_000),
  }).catch(() => {
    throw new Error("Linear could not be reached");
  });
  if (!response.ok) {
    throw new Error(`Linear answered with HTTP ${response.status}`);
  }

  const body: unknown = await response.json().catch(() => undefined);
  const answer = linearAnswer.safeParse(body);
  if (!answer.success) {
    throw new Error(
      `Linear's answer is not as expected:\n${z.prettifyError(answer.error)}`,
    );
  }
  return answer.data.data.project.projectMilestones.nodes;
}
