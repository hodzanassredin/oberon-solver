MODULE ModInv;
(* Выводимые инварианты модуля (ObvModInv; docs/findings/sweep_2026-12-26.md, раздел 6). Доказаны: hook — процедурная
	переменная, пишутся только процедуры, ставится до первого вызова (UseHook); state — целое, пишутся только константы
	0..3, по умолчанию 0 (UseState: индекс); mode — константы -1..2, начальный отрезок ставит -1 (UseMode); buf — NEW
	в теле и в Reset (UseBuf); cur — пишется только из buf (UseCur); ro- — экспорт только для чтения (UseRo); cnt —
	передаётся только по значению (UseCnt). Не доказаны: set — установщик пишет параметр (UseSet); n2 — пишется
	параметром (UseN2); inc — INC (UseInc); vr — на месте VAR-параметра (UseVr); ex* — пишут другие модули (UseEx);
	late — NEW после вызова (UseLate); pre — пишется из buf в начальном отрезке до NEW(buf) (cur — после: доказан) (UsePre); lp — NIL в LOOP
	(UseLp); cl — NIL в CLOSE (UseCl) *)

	TYPE R = POINTER TO RECORD n: INTEGER END; P = PROCEDURE;

	VAR hook: P; state, mode, n2, inc, vr, cnt: INTEGER; buf, cur, set, late, pre, lp, cl: R; ro-, ex*: R;
		tab: ARRAY 4 OF INTEGER;

	PROCEDURE A; BEGIN END A;
	PROCEDURE B; BEGIN END B;
	PROCEDURE Init; BEGIN END Init;
	PROCEDURE Bump (VAR x: INTEGER); BEGIN x := 1 END Bump;
	PROCEDURE Show (x: INTEGER); BEGIN END Show;

	PROCEDURE SetHook* (b: BOOLEAN); BEGIN IF b THEN hook := A ELSE hook := B END END SetHook;
	PROCEDURE SetState* (k: INTEGER); BEGIN IF k = 1 THEN state := 1 ELSIF k = 2 THEN state := 3 ELSE state := 0 END END SetState;
	PROCEDURE SetMode* (k: INTEGER); BEGIN IF k > 0 THEN mode := 2 ELSE mode := 0 END END SetMode;
	PROCEDURE Reset*; BEGIN NEW(buf); cur := buf END Reset;
	PROCEDURE Set* (r: R); BEGIN set := r END Set;
	PROCEDURE SetN2* (k: INTEGER); BEGIN n2 := k END SetN2;
	PROCEDURE Inc*; BEGIN INC(inc) END Inc;
	PROCEDURE Vr*; BEGIN Bump(vr); Show(cnt) END Vr;
	PROCEDURE Lp*; BEGIN LOOP lp := NIL; EXIT END END Lp;

	PROCEDURE UseHook*; BEGIN hook END UseHook;
	PROCEDURE UseState* (): INTEGER; BEGIN RETURN tab[state] END UseState;
	PROCEDURE UseMode*; BEGIN ASSERT((mode >= -1) & (mode <= 2)) END UseMode;
	PROCEDURE UseBuf* (): INTEGER; BEGIN RETURN buf.n END UseBuf;
	PROCEDURE UseCur* (): INTEGER; BEGIN RETURN cur.n END UseCur;
	PROCEDURE UseRo* (): INTEGER; BEGIN RETURN ro.n END UseRo;
	PROCEDURE UseCnt* (): INTEGER; BEGIN RETURN tab[cnt] END UseCnt;
	PROCEDURE UseSet* (): INTEGER; BEGIN RETURN set.n END UseSet;
	PROCEDURE UseN2* (): INTEGER; BEGIN RETURN tab[n2] END UseN2;
	PROCEDURE UseInc* (): INTEGER; BEGIN RETURN tab[inc] END UseInc;
	PROCEDURE UseVr* (): INTEGER; BEGIN RETURN tab[vr] END UseVr;
	PROCEDURE UseEx* (): INTEGER; BEGIN RETURN ex.n END UseEx;
	PROCEDURE UseLate* (): INTEGER; BEGIN RETURN late.n END UseLate;
	PROCEDURE UsePre* (): INTEGER; BEGIN RETURN pre.n END UsePre;
	PROCEDURE UseLp* (): INTEGER; BEGIN RETURN lp.n END UseLp;
	PROCEDURE UseCl* (): INTEGER; BEGIN RETURN cl.n END UseCl;

	PROCEDURE UseAfterCall* (p: P): INTEGER;	(* после чужого кода (процедурная переменная) инвариант снова верен *)
	BEGIN IF p # NIL THEN p END; IF buf.n > tab[state] THEN RETURN 1 END; RETURN 0
	END UseAfterCall;

BEGIN
	hook := A; mode := -1; pre := buf; NEW(buf); cur := buf; NEW(ro); NEW(ex); NEW(lp); NEW(set);
	NEW(cl); Init; NEW(late)
CLOSE
	cl := NIL
END ModInv.
