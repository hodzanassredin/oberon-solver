MODULE ObvRun;
(** Код завершения для bin/obv. Команды выставляют status, обёртка
	последней строкой зовёт ObvRun.Exit: оно печатает маркер
	«obv: exit N» и вызывает Kernel.Quit(N). Нет маркера — команда
	трапнула или не нашлась, обёртка возвращает 70 (ADR 0001).

	Также дымовые команды M0: ObvRun.Z3 (запрос (check-sat) к z3 из
	параметра --Z3=) и ObvRun.Trap (проверка обёртки). *)

	IMPORT Kernel, Console, Dialog, Strings, ObvBuf, ObvProc;

	VAR
		status*: INTEGER;

	PROCEDURE SetStatus* (s: INTEGER);
	BEGIN
		ASSERT((s >= 0) & (s < 256), 20);
		IF s > status THEN status := s END
	END SetStatus;

	PROCEDURE Note* (IN msg: ARRAY OF CHAR);
	(** Строка «obv: note: msg» в консоль: bin/obv verify переносит такие строки в stderr. *)
	BEGIN
		Console.WriteStr("obv: note: "); Console.WriteStr(msg); Console.WriteLn
	END Note;

	PROCEDURE Exit*;
		VAR s: ARRAY 16 OF CHAR;
	BEGIN
		Strings.IntToString(status, s);
		Console.WriteStr("obv: exit " + s); Console.WriteLn;
		Kernel.Quit(status)
	END Exit;

	PROCEDURE Z3Path* (OUT path: ARRAY OF CHAR);
	(** Путь к z3: параметр --Z3=, иначе "z3" из PATH. *)
		VAR res: INTEGER;
	BEGIN
		Dialog.GetPar("Z3", path, res);
		IF (res # 0) OR (path = "") THEN path := "z3" END
	END Z3Path;

	PROCEDURE Z3*;
		VAR p: ObvProc.Process; out: ObvBuf.Buffer; path: ARRAY 1024 OF CHAR; s: ARRAY 256 OF CHAR; r: INTEGER;
	BEGIN
		Z3Path(path);
		p := ObvProc.New(path); p.AddArg("-in");
		IF ~p.Start() THEN Console.WriteStr("obv: cannot start " + path); Console.WriteLn; SetStatus(2); RETURN END;
		out := ObvBuf.New();
		IF p.SendString('(check-sat)' + 0AX + '(echo "@@obv")' + 0AX) THEN
			r := p.ReadUntil("@@obv" + 0AX, 10000, out)
		ELSE r := ObvProc.error
		END;
		p.Close(1000);
		out.GetString(s);
		Console.WriteStr("z3: " + s); Console.WriteLn;
		IF (r # ObvProc.ok) OR (out.Find("sat" + 0AX, 0) # 0) THEN SetStatus(1) END
	END Z3;

	PROCEDURE Trap*;
	BEGIN
		HALT(100)
	END Trap;

	PROCEDURE Fail*;
	BEGIN
		SetStatus(1)
	END Fail;

BEGIN
	status := 0
END ObvRun.
