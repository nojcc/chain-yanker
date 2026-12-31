type Props = { children: string };

export function Code({ children }: Props) {
  return (
    <code className="rounded-code bg-line/50 px-1 text-small">{children}</code>
  );
}
