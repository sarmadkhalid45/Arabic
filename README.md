# Hala: Saudi Arabic from Urdu and English

A web app for learning everyday Saudi Arabic from zero. Every phrase has Arabic script, a pronunciation guide, English and Urdu, and the whole interface switches between English and Urdu.

- **Lessons**: 10 units, 82 phrases, each ending in a short check
- **Travel**: all 13 Saudi regions on a tile map, each with a short culture story, 4 phrases and a passport stamp
- **Letters**: all 28, marking the ones that sound different from Urdu
- **Games**: match, build the sentence, sixty-second sprint, Urdu/Arabic lookalike words, letter sounds
- **Talk**: 6 guided conversations, plus optional free chat with an AI partner
- **Review**: phrases return after 1, 3, 7, 16 and 35 days

Everything is free to use, with no sign-up. Progress is saved in the browser. There are no accounts and no database.

## Deploy on Vercel

1. Get this code onto the repository's `main` branch. Vercel deploys `main` to production.
2. Open [vercel.com/new](https://vercel.com/new), choose this repository and press **Deploy**. No settings are needed.

After that, every push to `main` deploys, and other branches get preview links.

### Turn on free chat (optional)

In Vercel, open **Settings → Environment Variables**, add all three, then redeploy:

| Variable | Value |
| --- | --- |
| `ANTHROPIC_API_KEY` | A key from the [Claude Console](https://platform.claude.com/) |
| `CLAUDE_MODEL` | A current [model ID](https://platform.claude.com/docs/en/about-claude/models/overview) that supports adaptive thinking and structured outputs |
| `CHAT_PASSCODE` | A long, hard-to-guess phrase you share with learners |

Chat stays off until all three exist, because each message costs API credit. There is no per-user rate limit, so also set a spend limit in the Console.

## Run locally

Needs Node 22.18 or newer.

```bash
npm install
npm run dev        # http://localhost:3000
npm test           # content and review-schedule checks
npm run typecheck
```

For free chat, copy `.env.example` to `.env.local` and fill it in.

## Edit the content

Everything taught lives in `content/`: `units.ts`, `regions.ts`, `scenes.ts`, `letters.ts` and `cousins.ts`. `npm test` catches duplicate meanings and Urdu letters typed into Arabic text.

The dialect is mostly Riyadh and central Saudi, with Jeddah variants in notes. Audio uses the device's own Arabic voice, which reads formal Arabic.
