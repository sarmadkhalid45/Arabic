import { z } from "zod";
export const topics = ["anything", "cafe", "taxi", "souq", "office", "family"] as const;
export const ReplySchema = z.object({
  arabic: z.string(), transliteration: z.string(), english: z.string(), urdu: z.string(),
  correction: z.object({ better: z.string(), english: z.string(), urdu: z.string() }).nullable(),
  suggestions: z.array(z.object({ arabic: z.string(), transliteration: z.string(), english: z.string(), urdu: z.string() })),
});
export type Reply = z.infer<typeof ReplySchema>;
export const RequestSchema = z.object({
  passcode: z.string().max(200),
  topic: z.enum(topics),
  messages: z.array(z.object({ role: z.enum(["user", "assistant"]), content: z.string().trim().min(1).max(600) })).min(1).max(40),
});
export type ChatError = "off" | "passcode" | "invalid" | "busy" | "declined" | "failed";
