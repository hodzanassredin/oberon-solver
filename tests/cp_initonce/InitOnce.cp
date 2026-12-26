MODULE InitOnce;
(* Выводимый инвариант «x # NIL» (docs/findings/sweep_2026-12-26.md, исправления; ObvVc.InitOnce): a — NEW в теле модуля
	до любого вызова и больше нигде не пишется — на входе процедур a # NIL (UseA доказана); b — NEW после вызова (обратный
	вызов мог застать b = NIL), c — пишется процедурой, d — экспорт * (пишут другие модули), e — NEW дважды: без
	допущения (UseB, UseC, UseD, UseE не доказаны) *)

	TYPE R = POINTER TO RECORD n: INTEGER END;

	VAR a, b, c, e: R; d*: R;

	PROCEDURE Init; BEGIN END Init;

	PROCEDURE SetC*; BEGIN c := NIL END SetC;

	PROCEDURE UseA* (): INTEGER; BEGIN RETURN a.n END UseA;

	PROCEDURE UseAInner (): INTEGER; BEGIN RETURN a.n END UseAInner;

	PROCEDURE UseB* (): INTEGER; BEGIN RETURN b.n END UseB;

	PROCEDURE UseC* (): INTEGER; BEGIN RETURN c.n END UseC;

	PROCEDURE UseD* (): INTEGER; BEGIN RETURN d.n END UseD;

	PROCEDURE UseE* (): INTEGER; BEGIN RETURN e.n END UseE;

BEGIN
	NEW(a); NEW(c); NEW(d); NEW(e); a.n := UseAInner(); Init; NEW(b); NEW(e)
END InitOnce.
