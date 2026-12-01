import { forwardRef, useEffect, useImperativeHandle, useRef, useState } from "react";
import type { Piece } from "../chain";
import { loadArt, paint } from "./render";

export const PieceArt = forwardRef<HTMLCanvasElement | null, { piece: Piece; mode?: "full" | "frame"; phase?: number; className?: string; label?: string }>(
  function PieceArt({ piece, mode = "frame", phase = -1, className, label }, ref) {
    const cv = useRef<HTMLCanvasElement>(null);
    const [ready, setReady] = useState(false);
    useImperativeHandle(ref, () => cv.current as HTMLCanvasElement);
    useEffect(() => { loadArt().then(() => setReady(true)); }, []);
    useEffect(() => { if (ready && cv.current) paint(cv.current, piece, mode, phase); }, [ready, piece, mode, phase]);
    return <canvas ref={cv} className={className} role="img" aria-label={label ?? `No. ${piece.id}`} />;
  },
);
