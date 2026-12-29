import { regions } from "./regions.ts";
import { units } from "./units.ts";
/** Everything a learner can be quizzed on, from lessons and from travel. */
export const allPhrases = [...units, ...regions].flatMap((x) => x.phrases);
export const phraseById = new Map(allPhrases.map((x) => [x.id, x]));
