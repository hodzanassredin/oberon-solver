MODULE VarGlob;
(* Глобал на месте VAR-параметра, вызываемая обращается к нему только через обратный вызов (hook) — ObvVc.ParamCbSafe
	(docs/findings/sweep_2026-12-26.md, исправления): Stat/Rd читают параметр только до первого вызова и после пишут его
	целиком — без обязательства «VAR argument distinct from global», глобал после вызова забыт (RdBad: обратный вызов мог
	записать res после r := 1 — ASSERT не доказан). Bump читает r после вызова hook, Wrap передаёт r по ссылке в Bump —
	обязательство остаётся (IncBad, WrapBad: FAIL). Log.Put — вызов через поле-процедуру приёмника (как ErrLog.String в
	Kernel): без обязательства *)

	TYPE Log = RECORD out: PROCEDURE (x: INTEGER) END;

	VAR res: INTEGER; hook: PROCEDURE; log: Log;

	PROCEDURE (VAR l: Log) Put (x: INTEGER), NEW; BEGIN l.out(x) END Put;

	PROCEDURE Stat (OUT r: INTEGER); BEGIN IF hook # NIL THEN hook END; r := 1 END Stat;

	PROCEDURE Rd (VAR r: INTEGER); BEGIN r := 1; IF hook # NIL THEN hook END END Rd;

	PROCEDURE Bump (VAR r: INTEGER); BEGIN IF hook # NIL THEN hook END; IF r < 100 THEN r := r + 1 END END Bump;

	PROCEDURE Wrap (VAR r: INTEGER); BEGIN Bump(r) END Wrap;

	PROCEDURE Get*; BEGIN Stat(res) END Get;

	PROCEDURE WrapBad*; BEGIN Wrap(res) END WrapBad;

	PROCEDURE Say*; BEGIN log.Put(1) END Say;

	PROCEDURE RdBad*; BEGIN Rd(res); ASSERT(res = 1) END RdBad;

	PROCEDURE IncBad*; BEGIN Bump(res) END IncBad;

	PROCEDURE Set* (p: PROCEDURE); BEGIN hook := p END Set;

END VarGlob.
