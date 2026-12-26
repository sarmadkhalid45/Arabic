"use client";
import { useId } from "react";
// Bands after Al-Qatt Al-Asiri, the wall painting of Asir in southern Saudi Arabia.
const R = "#e0342b", B = "#1d4ed8", Y = "#ffc51f", G = "#0d8a5a", K = "#15171c", O = "#f4772e";
type Shape = [d: string, fill: string];
const tiles: Shape[][] = [
  [["M0 40 20 6 40 40z", R], ["M10 40 20 23 30 40z", Y], ["M0 0h40L20 6z", B]],
  [["M20 2 38 20 20 38 2 20z", B], ["M20 11 29 20 20 29 11 20z", Y]],
  [["M0 0h20v20H0z", G], ["M20 20h20v20H20z", O], ["M5 5h10v10H5z", K]],
  [["M0 12 20 0 40 12V24L20 12 0 24z", R], ["M0 28 20 16 40 28V40L20 28 0 40z", B]],
  [["M0 0h40L20 20z", Y], ["M0 40h40L20 20z", G]],
  [["M4 40V8h6v32zM17 40V0h6v40zM30 40V8h6v32z", K], ["M0 34h40v6H0z", R]],
  [["M0 0 20 20 0 40z", O], ["M40 0 20 20 40 40z", B], ["M20 13 27 20 20 27 13 20z", K]],
  [["M0 40V30h10V20h10V10h10V0h10v40z", G], ["M20 40V30h10V20h10v20z", Y]],
  [["M0 0h40v40H0z", R], ["M20 4 24 16 36 20 24 24 20 36 16 24 4 20 16 16z", "#fff"], ["M20 14 26 20 20 26 14 20z", K]],
  [["M0 40 10 20 20 40zM20 40 30 20 40 40z", B], ["M0 0 10 20 20 0zM20 0 30 20 40 0z", Y]],
];
export function Band({ index, painted }: { index: number; painted: boolean }) {
  const id = useId();
  return (
    <svg className="band" width="100%" height="40" aria-hidden="true">
      <defs>
        <pattern id={id} width="40" height="40" patternUnits="userSpaceOnUse">
          {tiles[index % tiles.length].map(([d, fill], i) =>
            <path key={i} d={d} fill={fill} fillOpacity={painted ? 1 : 0.16} stroke={painted ? "none" : "#aab0bd"} strokeWidth="1" />)}
        </pattern>
      </defs>
      <rect width="100%" height="40" fill={`url(#${id})`} />
    </svg>
  );
}
