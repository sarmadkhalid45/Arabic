import type { Metadata } from "next";
import { notFound } from "next/navigation";
import { scenes } from "@/content/scenes";
import { ScenePlay } from "@/components/scene-play";
type Props = { params: Promise<{ scene: string }> };
export const dynamicParams = false;
export const generateStaticParams = () => scenes.map((s) => ({ scene: s.id }));
export async function generateMetadata({ params }: Props): Promise<Metadata> {
  const { scene } = await params;
  return { title: scenes.find((s) => s.id === scene)?.title.en };
}
export default async function Page({ params }: Props) {
  const { scene } = await params;
  const found = scenes.find((s) => s.id === scene);
  if (!found) notFound();
  return <ScenePlay key={found.id} scene={found} />;
}
