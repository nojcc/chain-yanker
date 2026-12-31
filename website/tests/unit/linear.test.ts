import { afterEach, expect, test, vi } from "vitest";
import {
  fetchMilestones,
  milestonesQuery,
} from "../../src/milestones/linear.ts";
import { sampleMilestones } from "../../src/milestones/sample.ts";

const apiKey = "made-up-key";
const [milestone] = sampleMilestones;

function answer(nodes: unknown[], hasNextPage = false) {
  return {
    data: {
      project: { projectMilestones: { nodes, pageInfo: { hasNextPage } } },
    },
  };
}

function stubLinear(respond: () => Promise<Response>) {
  const linear = vi.fn<typeof fetch>(respond);
  vi.stubGlobal("fetch", linear);
  return linear;
}

afterEach(() => {
  vi.unstubAllGlobals();
});

test("asks for nothing but names, descriptions, statuses and the order", () => {
  expect(milestonesQuery.match(/\w+/g)).toEqual(
    [
      "query Milestones projectId String",
      "project id projectId",
      "projectMilestones first 50",
      "nodes name description status sortOrder",
      "pageInfo hasNextPage",
    ].flatMap((line) => line.split(" ")),
  );
});

test("returns Linear's milestones", async () => {
  const linear = stubLinear(() =>
    Promise.resolve(Response.json(answer(sampleMilestones))),
  );
  await expect(fetchMilestones(apiKey)).resolves.toEqual(sampleMilestones);
  expect(linear).toHaveBeenCalledOnce();
});

test.each([undefined, ""])("fails without a key (%j)", async (missing) => {
  const linear = stubLinear(() => Promise.reject(new Error("unused")));
  await expect(fetchMilestones(missing)).rejects.toThrow(
    "LINEAR_API_KEY is not set",
  );
  expect(linear).not.toHaveBeenCalled();
});

test.each([
  {
    problem: "no connection",
    respond: () => Promise.reject(new TypeError(apiKey)),
    message: "could not be reached",
  },
  {
    problem: "no answer in time",
    respond: () => Promise.reject(new DOMException(apiKey, "TimeoutError")),
    message: "could not be reached",
  },
  {
    problem: "an HTTP error",
    respond: () => Promise.resolve(new Response(apiKey, { status: 401 })),
    message: "HTTP 401",
  },
  {
    problem: "an answer that isn't JSON",
    respond: () => Promise.resolve(new Response(apiKey)),
    message: "not as expected",
  },
  ...[
    {
      problem: "a list of errors",
      body: { ...answer(sampleMilestones), errors: [{ message: apiKey }] },
      message: "errors",
    },
    {
      problem: "no milestones",
      body: answer([]),
      message: "projectMilestones.nodes",
    },
    {
      problem: "more milestones than one page",
      body: answer(sampleMilestones, true),
      message: "hasNextPage",
    },
    {
      problem: "an unknown status",
      body: answer([{ ...milestone, status: apiKey }]),
      message: "nodes[0].status",
    },
    {
      problem: "a missing field",
      body: answer([{ ...milestone, name: undefined }]),
      message: "nodes[0].name",
    },
    {
      problem: "an extra field",
      body: answer([{ ...milestone, issues: apiKey }]),
      message: "issues",
    },
  ].map(({ body, ...rest }) => ({
    ...rest,
    respond: () => Promise.resolve(Response.json(body)),
  })),
])("fails on $problem, without repeating it", async ({ respond, message }) => {
  stubLinear(respond);
  const failure = await fetchMilestones(apiKey).catch(String);
  expect(failure).toContain(message);
  expect(failure).not.toContain(apiKey);
});
