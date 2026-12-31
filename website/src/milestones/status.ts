export const statusLabels = {
  done: "Done",
  inProgress: "In progress",
  notDone: "Not done",
} as const;

export type MilestoneStatus = keyof typeof statusLabels;
