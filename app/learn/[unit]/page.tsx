import type { Metadata } from "next";
import { notFound } from "next/navigation";
import { units } from "@/content/units";
import { Lesson } from "@/components/lesson";
type Props = { params: Promise<{ unit: string }> };
export const dynamicParams = false;
export const generateStaticParams = () => units.map((u) => ({ unit: u.id }));
export async function generateMetadata({ params }: Props): Promise<Metadata> {
  const { unit } = await params;
  return { title: units.find((u) => u.id === unit)?.title.en };
}
export default async function Page({ params }: Props) {
  const { unit } = await params;
  const found = units.find((u) => u.id === unit);
  if (!found) notFound();
  return <Lesson key={found.id} unit={found} />;
}
