import type { LinearMilestone } from "./schema.ts";

export const sampleMarker = "Made-up milestone";

export const sampleMilestones: LinearMilestone[] = [
  {
    name: `${sampleMarker} that is done`,
    description: "It shows `code`, *emphasis* and **strong** text.",
    status: "done",
    sortOrder: 1,
  },
  {
    name: `${sampleMarker} without a description`,
    description: null,
    status: "done",
    sortOrder: 2,
  },
  {
    name: `${sampleMarker} that is next`,
    description: "The first one that isn't done gets this label.",
    status: "next",
    sortOrder: 3,
  },
  {
    name: `${sampleMarker} that comes later`,
    description: "Everything after the next one has the same label.",
    status: "unstarted",
    sortOrder: 5,
  },
  {
    name: `${sampleMarker} with a name that is long enough to need a second line on a phone and on a wide screen`,
    description: "The order is Linear's, not the order of this list.",
    status: "overdue",
    sortOrder: 4,
  },
];
