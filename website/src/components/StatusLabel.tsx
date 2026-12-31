import { statusLabels, type MilestoneStatus } from "../milestones/status.ts";

const styles: Record<MilestoneStatus, { text: string; mark: string }> = {
  done: { text: "text-ink", mark: "bg-current" },
  inProgress: {
    text: "text-accent",
    mark: "bg-linear-to-r from-current from-50% to-transparent to-50%",
  },
  notDone: { text: "text-muted", mark: "" },
};

type Props = { status: MilestoneStatus };

export function StatusLabel({ status }: Props) {
  const { text, mark } = styles[status];
  return (
    <p
      className={`flex shrink-0 items-center gap-2 text-small font-bold wide:w-32 ${text}`}
    >
      <span aria-hidden className={`size-4 border-2 border-current ${mark}`} />
      {statusLabels[status]}
    </p>
  );
}
