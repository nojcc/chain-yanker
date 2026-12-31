import { expect, test, vi } from "vitest";
import { loadMilestones } from "../../src/milestones/load.ts";
import { sampleMilestones } from "../../src/milestones/sample.ts";

const options = { useSample: true, apiKey: undefined };

test("keeps Linear's order and gives each milestone one of three statuses", async () => {
  const milestones = await loadMilestones(options);
  expect(milestones.map(({ status }) => status)).toEqual([
    "done",
    "done",
    "inProgress",
    "notDone",
    "notDone",
  ]);
  expect(milestones.map(({ name }) => name)).toEqual(
    [0, 1, 2, 4, 3].map((index) => sampleMilestones[index]?.name),
  );
});

test("never uses the made-up milestones in place of a missing key", async () => {
  await expect(
    loadMilestones({ ...options, useSample: false }),
  ).rejects.toThrow("LINEAR_API_KEY is not set");
});

test("names the milestone whose Markdown isn't supported", async () => {
  const [milestone] = sampleMilestones;
  if (!milestone) throw new Error("There are no made-up milestones");
  vi.spyOn(sampleMilestones, "toSorted").mockReturnValue([
    { ...milestone, description: "[a link](https://example.com)" },
  ]);
  await expect(loadMilestones(options)).rejects.toThrow(milestone.name);
});
