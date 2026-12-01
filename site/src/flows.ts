import { useSyncExternalStore } from "react";

export type Phase = "sign" | "pending" | "done" | "fail";
export interface Flow { phase: Phase; step: number; hash?: string; message?: string; data: Record<string, unknown>; at: number }

const store = new Map<string, Flow>();
const listeners = new Set<() => void>();
const mounted = new Map<string, number>();
let version = 0;
const emit = () => { version++; for (const l of listeners) l(); };
const sub = (l: () => void) => { listeners.add(l); return () => { listeners.delete(l); }; };

export const getFlow = (key: string) => store.get(key) ?? null;

export function setFlow(key: string, patch: Partial<Flow> | null) {
  if (!patch) { if (store.delete(key)) emit(); return; }
  const prev = store.get(key);
  store.set(key, {
    phase: patch.phase ?? prev?.phase ?? "sign", step: patch.step ?? prev?.step ?? 0,
    hash: "hash" in patch ? patch.hash : prev?.hash, message: "message" in patch ? patch.message : prev?.message,
    data: { ...(prev?.data ?? {}), ...(patch.data ?? {}) }, at: Date.now(),
  });
  emit();
}

export function useFlow(key: string) {
  useSyncExternalStore(sub, () => version);
  return store.get(key) ?? null;
}

export const useFlowVersion = () => useSyncExternalStore(sub, () => version);
export const isShowing = (key: string) => (mounted.get(key) ?? 0) > 0;

export function showFlow(key: string) {
  mounted.set(key, (mounted.get(key) ?? 0) + 1);
  emit();
  return () => { mounted.set(key, Math.max(0, (mounted.get(key) ?? 1) - 1)); emit(); };
}

export const live = (f: Flow | null) => !!f && (f.phase === "sign" || f.phase === "pending");
