MODULE Obv_devProc;
(** Тесты ObvProc: эхо через cat, таймаут и kill, неудачный exec,
	постоянный сеанс z3 (путь из --Z3=, см. bin/obv). *)

	IMPORT Services, UnitAssert, ObvBuf, ObvProc, ObvRun;

	PROCEDURE TestCatEcho*;
		VAR p: ObvProc.Process; out: ObvBuf.Buffer; r: INTEGER; s: ARRAY 64 OF CHAR;
	BEGIN
		p := ObvProc.New("cat");
		UnitAssert.True(p.Start(), "cat запущен");
		out := ObvBuf.New();
		UnitAssert.True(p.SendString("one" + 0AX + "@@" + 0AX + "two" + 0AX + "@@" + 0AX), "запись");
		r := p.ReadUntil("@@" + 0AX, 5000, out);
		UnitAssert.EqualInt(ObvProc.ok, r, "первый ответ");
		out.GetString(s); UnitAssert.EqualStr("one" + 0AX + "@@" + 0AX, s, "до маркера включительно");
		out.Clear; r := p.ReadUntil("@@" + 0AX, 5000, out);
		UnitAssert.EqualInt(ObvProc.ok, r, "второй ответ");
		out.GetString(s); UnitAssert.EqualStr("two" + 0AX + "@@" + 0AX, s, "остаток после маркера сохранён");
		p.CloseInput;
		out.Clear; r := p.ReadUntil("", 5000, out);
		UnitAssert.EqualInt(ObvProc.eof, r, "eof после закрытия stdin");
		UnitAssert.True(p.Wait(5000), "cat завершился");
		UnitAssert.EqualInt(0, p.exitCode, "код выхода cat")
	END TestCatEcho;

	PROCEDURE TestTimeoutKill*;
		VAR p: ObvProc.Process; out: ObvBuf.Buffer; r: INTEGER; t0, dt: LONGINT;
	BEGIN
		p := ObvProc.New("sleep"); p.AddArg("30");
		UnitAssert.True(p.Start(), "sleep запущен");
		out := ObvBuf.New();
		t0 := Services.Ticks();
		r := p.ReadUntil("never", 300, out);
		dt := Services.Ticks() - t0;
		UnitAssert.EqualInt(ObvProc.timeout, r, "таймаут");
		UnitAssert.True((dt >= 250) & (dt < 3000), "срок соблюдён");
		UnitAssert.True(p.running, "процесс ещё жив");
		p.Kill;
		UnitAssert.True(~p.running, "убит");
		UnitAssert.EqualInt(128 + 9, p.exitCode, "SIGKILL")
	END TestTimeoutKill;

	PROCEDURE TestExecFails*;
		VAR p: ObvProc.Process; out: ObvBuf.Buffer; r: INTEGER;
	BEGIN
		p := ObvProc.New("/nonexistent/obv-no-such-binary");
		UnitAssert.True(p.Start(), "fork удался");
		out := ObvBuf.New();
		r := p.ReadUntil("x", 5000, out);
		UnitAssert.EqualInt(ObvProc.eof, r, "eof");
		UnitAssert.True(p.Wait(5000), "дочерний вышел");
		UnitAssert.EqualInt(127, p.exitCode, "код 127")
	END TestExecFails;

	PROCEDURE TestZ3Session*;
	(** Один процесс z3 на несколько запросов: push/pop, unsat затем sat. *)
		VAR p: ObvProc.Process; out: ObvBuf.Buffer; r: INTEGER; path: ARRAY 1024 OF CHAR; ok: BOOLEAN;
	BEGIN
		ObvRun.Z3Path(path);
		p := ObvProc.New(path); p.AddArg("-in");
		UnitAssert.True(p.Start(), "z3 запущен");
		out := ObvBuf.New();
		ok := p.SendString("(declare-const x Int)" + 0AX + "(push 1)(assert (< x x))(check-sat)(pop 1)" + 0AX
			+ '(echo "@@obv")' + 0AX);
		r := p.ReadUntil("@@obv" + 0AX, 10000, out);
		UnitAssert.EqualInt(ObvProc.ok, r, "ответ 1");
		UnitAssert.True(out.Equals("unsat" + 0AX + "@@obv" + 0AX), "unsat");
		out.Clear;
		ok := p.SendString("(push 1)(assert (> x 3))(check-sat)(get-value (x))(pop 1)" + 0AX + '(echo "@@obv")' + 0AX);
		r := p.ReadUntil("@@obv" + 0AX, 10000, out);
		UnitAssert.EqualInt(ObvProc.ok, r, "ответ 2");
		UnitAssert.EqualInt(0, out.Find("sat" + 0AX, 0), "sat");
		UnitAssert.True(out.Find("((x ", 0) > 0, "модель");
		p.Close(2000);
		UnitAssert.EqualInt(0, p.exitCode, "z3 вышел сам по закрытию stdin")
	END TestZ3Session;

END Obv_devProc.
