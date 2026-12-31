export const statusLabels = {
  done: "Done",
  next: "Next",
  notDone: "Not done",
} as const;

export type MilestoneStatus = keyof typeof statusLabels;
