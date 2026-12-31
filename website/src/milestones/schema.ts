import { z } from "astro/zod";

const linearMilestone = z.strictObject({
  name: z.string().trim().min(1),
  description: z.string().nullable(),
  status: z.enum(["done", "next", "overdue", "unstarted"]),
  sortOrder: z.number(),
});

export type LinearMilestone = z.infer<typeof linearMilestone>;

export const linearAnswer = z.strictObject({
  data: z.strictObject({
    project: z.strictObject({
      projectMilestones: z.strictObject({
        nodes: z.array(linearMilestone).min(1),
        pageInfo: z.strictObject({ hasNextPage: z.literal(false) }),
      }),
    }),
  }),
});
