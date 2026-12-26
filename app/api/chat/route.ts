import { createHash, timingSafeEqual } from "node:crypto";
import Anthropic from "@anthropic-ai/sdk";
import { betaZodOutputFormat } from "@anthropic-ai/sdk/helpers/beta/zod";
import { ReplySchema, RequestSchema, type ChatError } from "@/lib/chat";

export const maxDuration = 60;
export const dynamic = "force-dynamic";

// All three are required: without the passcode anyone who finds the site could spend your API credit.
const config = () => {
  const { ANTHROPIC_API_KEY: key, CLAUDE_MODEL: model, CHAT_PASSCODE: passcode } = process.env;
  return key && model && passcode ? { key, model, passcode } : null;
};
const fail = (error: ChatError, status: number) => Response.json({ error }, { status });
const digest = (s: string) => createHash("sha256").update(s).digest();

const system = `You are Saad, a friendly Saudi from Riyadh, chatting with a beginner who is learning Saudi Arabic from Urdu and English.

How you talk:
- Use everyday Saudi dialect (wesh, abgha, al-ḥeen, wayn), never formal Arabic.
- Keep each reply to one or two short sentences a beginner can follow, and usually end with a simple question.
- Stay in the scene the learner chose. Keep it suitable for all ages.
- The learner may write Arabic, Latin-letter Arabic, Urdu or English. Always reply in Arabic.

Fields:
- arabic: your reply in Arabic script. transliteration: how a Saudi says it, in Latin letters, with g for ق and ʿ for ع.
- english, urdu: the meaning of your reply. Write Urdu in Urdu script.
- correction: if the learner's last message was Arabic with a real mistake, or was in Urdu or English, give the natural Saudi way to say it in "better" and a one-sentence explanation in both languages. Otherwise null. Never correct spelling variants or missing vowel marks.
- suggestions: exactly two short, different replies the learner could send next.`;

export function GET() {
  return Response.json({ enabled: config() !== null });
}

export async function POST(request: Request) {
  const env = config();
  if (!env) return fail("off", 503);
  const parsed = RequestSchema.safeParse(await request.json().catch(() => null));
  if (!parsed.success) return fail("invalid", 400);
  const { passcode, topic, messages } = parsed.data;
  if (!timingSafeEqual(digest(passcode), digest(env.passcode))) return fail("passcode", 401);
  if (messages[0].role !== "user" || messages.at(-1)!.role !== "user") return fail("invalid", 400);

  try {
    const client = new Anthropic({ apiKey: env.key, timeout: 50_000, maxRetries: 0 });
    const response = await client.beta.messages.parse({
      model: env.model,
      max_tokens: 8000,
      system: `${system}\n\nScene: ${topic}`,
      messages,
      output_config: { effort: "low", format: betaZodOutputFormat(ReplySchema) },
      betas: ["server-side-fallback-2026-07-01"],
      fallbacks: "default",
    });
    if (response.stop_reason === "refusal") return fail("declined", 422);
    if (response.stop_reason !== "end_turn" || !response.parsed_output) return fail("failed", 502);
    return Response.json(response.parsed_output);
  } catch (error) {
    if (error instanceof Anthropic.RateLimitError) return fail("busy", 429);
    if (error instanceof Anthropic.APIError) console.error("Claude API error", error.status, error.message);
    else console.error("Chat failed", error);
    return fail("failed", 502);
  }
}
