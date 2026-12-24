MODULE FrSrcUse;
(* Клиент FrSrc: рамки из заглушки (bin/obv verify --src-root tests/frames/src). *)

	IMPORT S := FrSrc;

	VAR g: INTEGER;

	PROCEDURE KeepsOwn*;
	BEGIN
		g := 1; S.Hit; ASSERT(g = 1)	(* рамка Hit: hits (secret клиенту не виден) *)
	END KeepsOwn;

	PROCEDURE KeepsMisses*;
		VAR m: INTEGER;
	BEGIN
		m := S.misses; S.Hit; ASSERT(S.misses = m)
	END KeepsMisses;

	PROCEDURE HeapOnly*;
		VAR m: INTEGER;
	BEGIN
		g := 1; m := S.misses; S.Set(NIL); ASSERT((g = 1) & (S.misses = m))	(* рамка Set: только куча *)
	END HeapOnly;

	PROCEDURE HitsChange*;
		VAR h: INTEGER;
	BEGIN
		h := S.hits; S.Hit; ASSERT(S.hits = h)	(* hits в рамке — не доказывается *)
	END HitsChange;

	PROCEDURE NoFrame*;
	BEGIN
		g := 1; S.Plain; ASSERT(g = 1)	(* без рамки и контракта — как раньше: свои глобальные забываются *)
	END NoFrame;

END FrSrcUse.
