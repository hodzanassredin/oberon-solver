MODULE FormalUse;
(* Модуль B: вызовы FormalLib проверяются по её контрактам Formal (заглушка генерируется на лету:
	bin/obv verify FormalUse.cp --src-root examples/formal/srcroot). *)

	IMPORT L := FormalLib;

	VAR g: INTEGER;

	PROCEDURE Use*;
		VAR c, q, x, t: INTEGER; v: L.Vec;
	BEGIN
		c := L.Clamp(500);
		q := L.Div(10, c + 1);	(* c + 1 > 0 — из ensures Clamp *)
		x := 5; L.Inc(x);
		ASSERT(x = 6);	(* ensures Inc: x = old(x) + 1 *)
		L.Fill(v, 7);
		ASSERT(L.Get(v, 3) = 7);	(* requires Get — InRange (Pure); ensures Fill — FORALL k *)
		v[2] := 1; L.Swap(v, 2, 3);
		ASSERT((v[2] = 7) & (v[3] = 1) & (v[4] = 7));	(* ensures Swap: old(a) *)
		t := L.Total(v, 2);
		ASSERT(t = 14)	(* ensures Total: Sum (рекурсивная Pure) *)
	END Use;

	PROCEDURE Frame*;
		VAR m: INTEGER;
	BEGIN
		g := 1; m := L.misses; L.Hit;
		ASSERT((g = 1) & (L.misses = m))	(* рамка Hit из заглушки: только hits *)
	END Frame;

END FormalUse.
