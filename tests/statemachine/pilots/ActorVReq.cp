MODULE ActorVReq;
(* Пилот TASK.md 16.2-16.4 на ActorV (копия, active_bb не меняется): слоты таймеров и запросов ActorV
	(Actor/ModActive/V.cp 803a368e: NewTimer, SlotOf, DropSlot, RequestX, ReplyX, CancelX, ветвь тайм-аута FireTimers).
	Изменено для верификатора: таблица слотов — массив записей в куче вместо участков вне кучи (TSAt), куча сроков
	(Up/Down/SwapTE) и письма (MakeBlock/Send) убраны — их состояние протокол слота не трогает.
	Протокол слота в Formal: машина Slot (sFree -> sTimer | sRequest -> sFree, начальное sFree); записи p.what
	проверяются по рёбрам автоматически (16.1, без F.To). Запрос — диалог Req (16.2) у стороны-запросчика:
	ReplyX/тайм-аут закрывают его. Свойство «ответ принят только на текущий запрос слота» — StaleRejected:
	FAIL (поколение 8 бит: после 255 повторных занятий слота старый номер снова совпадает, см. docs/discussion/state-machines.md, 7). *)

	IMPORT F := Formal;

	CONST
		sFree = 0; sTimer = 1; sRequest = 2;
		cap = 64;

	TYPE
		TS = POINTER TO RECORD what, gen, pos, blk: INTEGER END;

	VAR
		ts: ARRAY cap OF TS;
		tsHi, tsFree: INTEGER;

	PROCEDURE NewTimer (what, blk: INTEGER; OUT id: INTEGER): BOOLEAN;
		VAR s: INTEGER; p: TS;
	BEGIN
		IF F.check THEN F.Requires((what = sTimer) OR (what = sRequest)); F.Requires((tsFree >= -1) & (tsFree < tsHi) & (tsHi >= 0) & (tsHi <= cap)) END;
		id := 0;
		IF tsFree >= 0 THEN s := tsFree; p := ts[s]; IF p = NIL THEN RETURN FALSE END; tsFree := p.pos;
			IF (tsFree < -1) OR (tsFree >= tsHi) THEN tsFree := -1 END
		ELSE
			IF tsHi >= cap THEN RETURN FALSE END;
			s := tsHi; NEW(p); ts[s] := p; INC(tsHi); p.gen := 0; p.what := sFree
		END;
		IF p.what # sFree THEN RETURN FALSE END;
		p.gen := p.gen MOD 255 + 1; p.what := what; p.blk := blk;
		id := s * 256 + p.gen;
		RETURN TRUE
	END NewTimer;

	PROCEDURE SlotOf (id: INTEGER): INTEGER;
	(* Пост: слот живого таймера id или -1. *)
		VAR s: INTEGER; p: TS;
	BEGIN
		IF F.check THEN F.Requires((tsHi >= 0) & (tsHi <= cap)); F.Ensures((F.ResultInt() = -1) OR (F.ResultInt() >= 0) & (F.ResultInt() < tsHi)) END;
		IF id <= 0 THEN RETURN -1 END;
		s := id DIV 256;
		IF s >= tsHi THEN RETURN -1 END;
		p := ts[s]; IF p = NIL THEN RETURN -1 END;
		IF (p.what = sFree) OR (p.gen # id MOD 256) THEN RETURN -1 END;
		RETURN s
	END SlotOf;

	PROCEDURE DropSlot (s: INTEGER);
	(* Слот s — в свободные. *)
		VAR p: TS;
	BEGIN
		IF F.check THEN F.Requires((s >= 0) & (s < tsHi) & (tsHi <= cap)) END;
		p := ts[s];
		IF p # NIL THEN p.what := sFree; p.pos := tsFree; tsFree := s END
	END DropSlot;

	PROCEDURE CancelX* (id: INTEGER): BOOLEAN;
		VAR s: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((tsHi >= 0) & (tsHi <= cap)) END;
		s := SlotOf(id);
		IF s < 0 THEN RETURN FALSE END;
		DropSlot(s);
		RETURN TRUE
	END CancelX;

	PROCEDURE ReplyX* (rid: INTEGER): BOOLEAN;
	(* ответ на запрос rid: принят, если слот жив (иначе late) *)
		VAR s: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((tsHi >= 0) & (tsHi <= cap)) END;
		IF rid # 0 THEN
			s := SlotOf(rid);
			IF s < 0 THEN RETURN FALSE END;
			DropSlot(s)
		END;
		RETURN TRUE
	END ReplyX;

	PROCEDURE Fire* (s: INTEGER);
	(* ветвь FireTimers для слота s, чей срок наступил: письмо Timeout(id) (или письмо таймера) и слот — в свободные *)
		VAR p: TS;
	BEGIN
		IF F.check THEN F.Requires((s >= 0) & (s < tsHi) & (tsHi <= cap)) END;
		p := ts[s];
		IF (p # NIL) & (p.what # sFree) THEN p.blk := 0; DropSlot(s) END
	END Fire;

	PROCEDURE Reuse* (g0, k: INTEGER): INTEGER;
	(* поколение слота после k занятий подряд (NewTimer: gen := gen MOD 255 + 1): замкнутая форма доказана *)
		VAR g, i: INTEGER;
	BEGIN
		IF F.check THEN F.Requires((g0 >= 1) & (g0 <= 255) & (k >= 0) & (k <= 100000)); F.Ensures(F.ResultInt() = (g0 - 1 + k) MOD 255 + 1) END;
		g := g0; i := 0;
		WHILE i < k DO
			IF F.check THEN F.Invariant((i >= 0) & (i <= k) & (g = (g0 - 1 + i) MOD 255 + 1)); F.Decreases(k - i) END;
			g := g MOD 255 + 1; INC(i)
		END;
		RETURN g
	END Reuse;

	PROCEDURE StaleRejected* (s, g0, k: INTEGER);
	(* свойство протокола запроса: номер id0 = s * 256 + g0 запроса, после которого слот s заняли ещё k >= 1 раз, не равен
		номеру текущего жильца s * 256 + Reuse(g0, k) — ReplyX/CancelX со старым номером не трогают чужой запрос или таймер.
		FAIL: k = 255 (поколение 8 бит возвращается к g0) *)
	BEGIN
		IF F.check THEN F.Requires((s >= 0) & (s < cap) & (g0 >= 1) & (g0 <= 255) & (k >= 1) & (k <= 100000)) END;
		ASSERT(s * 256 + Reuse(g0, k) # s * 256 + g0)
	END StaleRejected;

	PROCEDURE FreshBelow255* (s, g0, k: INTEGER);
	(* граница: при 1 <= k <= 254 старый номер не совпадает с новым — доказано; ошибка ровно на k MOD 255 = 0 *)
	BEGIN
		IF F.check THEN F.Requires((s >= 0) & (s < cap) & (g0 >= 1) & (g0 <= 255) & (k >= 1) & (k <= 254)) END;
		ASSERT(s * 256 + Reuse(g0, k) # s * 256 + g0)
	END FreshBelow255;

BEGIN
	IF F.check THEN
		F.States("Slot", "sFree sTimer sRequest");
		F.Transition("Slot", "-> sFree; sFree -> sTimer | sRequest; sTimer | sRequest -> sFree");
		F.StateField("Slot", "TS.what")
	END;
	tsHi := 0; tsFree := -1
END ActorVReq.
