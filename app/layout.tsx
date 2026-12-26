import type { Metadata, Viewport } from "next";
import "@fontsource-variable/readex-pro";
import "@fontsource/noto-nastaliq-urdu/arabic-400.css";
import "@fontsource/noto-nastaliq-urdu/arabic-600.css";
import "./globals.css";
import { Shell } from "@/components/shell";

export const metadata: Metadata = {
  title: { default: "Hala: Saudi Arabic from Urdu and English", template: "%s | Hala" },
  description: "Learn everyday Saudi Arabic from scratch with short lessons, games and conversations, explained in English and Urdu.",
};
export const viewport: Viewport = { themeColor: "#1d4ed8" };

export default function RootLayout({ children }: { children: React.ReactNode }) {
  return (
    <html lang="en" suppressHydrationWarning>
      <body><Shell>{children}</Shell></body>
    </html>
  );
}
