import type { Metadata } from "next";
import { notFound } from "next/navigation";
import { regions } from "@/content/regions";
import { Stop } from "@/components/stop";
type Props = { params: Promise<{ region: string }> };
export const dynamicParams = false;
export const generateStaticParams = () => regions.map((r) => ({ region: r.id }));
export async function generateMetadata({ params }: Props): Promise<Metadata> {
  const { region } = await params;
  return { title: regions.find((r) => r.id === region)?.name.en };
}
export default async function Page({ params }: Props) {
  const { region } = await params;
  const found = regions.find((r) => r.id === region);
  if (!found) notFound();
  return <Stop key={found.id} region={found} />;
}
