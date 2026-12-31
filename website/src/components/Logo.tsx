import { logoWords } from "../content.ts";

export function Logo() {
  const [first, second] = logoWords;
  return (
    <h1 className="logo">
      <span>{first}</span> <span>{second}</span>
    </h1>
  );
}
