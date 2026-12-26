import type { Metadata } from "next";
import { games } from "@/components/game-list";
import { GamePage } from "@/components/games";
type Props = { params: Promise<{ game: string }> };
export const dynamicParams = false;
export const generateStaticParams = () => games.map((g) => ({ game: g.id }));
export async function generateMetadata({ params }: Props): Promise<Metadata> {
  const { game } = await params;
  return { title: games.find((g) => g.id === game)?.title.en };
}
export default async function Page({ params }: Props) { return <GamePage id={(await params).game} />; }
