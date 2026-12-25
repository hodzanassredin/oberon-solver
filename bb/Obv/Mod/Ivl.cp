MODULE ObvIvl;
(** Мини-промежуточный язык проверки (TASK.md 13.6, docs/discussion/ivl.md) между генерацией условий
	(ObvVc) и печатью SMT. Программа — дерево команд:
		assume t        — допущение (терм SMT-LIB);
		assert #n L:C label: g — проверка (n — номер в порядке выдачи обязательств);
		havoc x y ...   — новые значения переменных (имена констант SMT, SSA);
		choice { S1 } or { S2 } ... — недетерминированный выбор продолжений.
	Узел дерева — команда; его дети — продолжения после неё (несколько продолжений — выбор).
	Проверка не меняет путь: семантика — «assert g; S» = g /\ wp(S); выбор — конъюнкция ветвей.

	Построение (этап 1, ObvVc.AddObligation): генератор по-прежнему ведёт список допущений пути, а
	Assert синхронизирует с ним текущий путь программы (общий префикс по указателю на терм переиспользуется,
	расхождение — новая ветвь), так что дерево — точная запись путей всех обязательств. Допущения
	обязательства генератор берёт из программы (PathAssumptions), а не из своего списка.

	Обращения к ObvAst.Names.Get здесь ровно те же, что у прежнего AddAll (по одному на элемент списка
	пути), — детерминированная мера работы (ObvVc.Work) не меняется. *)

	IMPORT ObvStr, A := ObvAst;

	CONST
		root* = 0; assume* = 1; assert* = 2; havoc* = 3;
		(** происхождение havoc (Node.what) *)
		hOther* = 0; hLoop* = 1; hCall* = 2; hImported* = 3; hIndirect* = 4; hMethod* = 5; hAbstract* = 6;
		minCap = 4;
		scanKids = 8;	(* продолжение пути ищется среди последних scanKids детей *)
		sameChars = 4000;	(* равенство термов по тексту — только для коротких (дальше — по указателю) *)

	TYPE
		Str = ObvStr.Str;
		Node* = POINTER TO RECORD
			kind-: INTEGER;
			term-: Str;	(** assume: допущение; assert: цель *)
			label-: Str;	(** assert *)
			line-, col-, id-: INTEGER;	(** assert *)
			vars-: A.Names;	(** havoc *)
			what-: INTEGER;	(** havoc: hLoop, hCall, ... (line, col — место) *)
			name-: Str;	(** havoc: вызываемая процедура или NIL *)
			parent-: Node;
			nk: INTEGER;
			kids: POINTER TO ARRAY OF Node
		END;
		Program* = POINTER TO RECORD
			root-: Node;
			asserts-: INTEGER;
			stamp-: INTEGER;	(** число созданных узлов (окна havoc в ObvVc: менялась ли программа) *)
			np: INTEGER;
			path: POINTER TO ARRAY OF Node	(* текущий путь: узлы assume/havoc от корня *)
		END;

	PROCEDURE NewNode (kind: INTEGER; parent: Node): Node;
		VAR n: Node; na: POINTER TO ARRAY OF Node; i: INTEGER;
	BEGIN
		NEW(n); n.kind := kind; n.parent := parent; n.nk := 0; n.kids := NIL;
		IF parent # NIL THEN
			IF parent.kids = NIL THEN NEW(parent.kids, minCap)
			ELSIF parent.nk = LEN(parent.kids^) THEN
				NEW(na, 2 * parent.nk); FOR i := 0 TO parent.nk - 1 DO na[i] := parent.kids[i] END; parent.kids := na
			END;
			parent.kids[parent.nk] := n; INC(parent.nk)
		END;
		RETURN n
	END NewNode;

	PROCEDURE New* (): Program;
		VAR p: Program;
	BEGIN
		NEW(p); p.root := NewNode(root, NIL); p.asserts := 0; p.np := 0; NEW(p.path, 16);
		RETURN p
	END New;

	PROCEDURE (n: Node) Kids* (): INTEGER, NEW;
	BEGIN
		RETURN n.nk
	END Kids;

	PROCEDURE (n: Node) Kid* (i: INTEGER): Node, NEW;
	BEGIN
		ASSERT((i >= 0) & (i < n.nk), 20);
		RETURN n.kids[i]
	END Kid;

	PROCEDURE (p: Program) Push (n: Node), NEW;
		VAR na: POINTER TO ARRAY OF Node; i: INTEGER;
	BEGIN
		IF p.np = LEN(p.path^) THEN
			NEW(na, 2 * p.np); FOR i := 0 TO p.np - 1 DO na[i] := p.path[i] END; p.path := na
		END;
		p.path[p.np] := n; INC(p.np)
	END Push;

	PROCEDURE (p: Program) Tip (): Node, NEW;
	BEGIN
		IF p.np = 0 THEN RETURN p.root ELSE RETURN p.path[p.np - 1] END
	END Tip;

	PROCEDURE Same (a, b: Str): BOOLEAN;
	(* один терм: тот же указатель или равный текст не длиннее sameChars *)
		VAR i: INTEGER;
	BEGIN
		IF a = b THEN RETURN TRUE END;
		i := 0;
		WHILE (i < sameChars) & (a[i] = b[i]) & (a[i] # 0X) DO INC(i) END;
		RETURN (i < sameChars) & (a[i] = b[i])
	END Same;

	PROCEDURE (p: Program) SyncTo* (asm: A.Names; upto: INTEGER; count: BOOLEAN), NEW;
	(** текущий путь := первые upto допущений asm (havoc на совпавшем префиксе сохраняются);
		count — обращения к asm через Get (мера работы, как у прежнего AddAll), иначе через At *)
		VAR i, j, k: INTEGER; x: Str; par, last: Node;
	BEGIN
		ASSERT((upto >= 0) & (upto <= asm.len), 20);
		i := 0; j := 0; x := NIL;
		LOOP
			IF i = p.np THEN EXIT END;
			IF p.path[i].kind = havoc THEN INC(i)
			ELSIF j = upto THEN EXIT
			ELSE
				IF count THEN x := asm.Get(j) ELSE x := asm.At(j) END;
				IF ~Same(p.path[i].term, x) THEN EXIT END;
				x := NIL; INC(i); INC(j)
			END
		END;
		p.np := i;
		WHILE j < upto DO
			IF x = NIL THEN IF count THEN x := asm.Get(j) ELSE x := asm.At(j) END END;
			par := p.Tip();
			k := par.nk - 1; WHILE (k >= 0) & (k >= par.nk - scanKids) & ~((par.kids[k].kind = assume) & Same(par.kids[k].term, x)) DO DEC(k) END;
			IF (k >= 0) & (k >= par.nk - scanKids) THEN p.Push(par.kids[k])
			ELSE last := NewNode(assume, par); last.term := x; p.Push(last); INC(p.stamp)
			END;
			x := NIL; INC(j)
		END
	END SyncTo;

	PROCEDURE (p: Program) Sync* (asm: A.Names), NEW;
	(** текущий путь := допущения asm (havoc на совпавшем префиксе сохраняются) *)
	BEGIN
		p.SyncTo(asm, asm.len, TRUE)
	END Sync;

	PROCEDURE (p: Program) Assume* (t: Str), NEW;
	(** assume t в конце текущего пути *)
		VAR n: Node;
	BEGIN
		ASSERT(t # NIL, 20);
		n := NewNode(assume, p.Tip()); n.term := t; p.Push(n); INC(p.stamp)
	END Assume;

	PROCEDURE (p: Program) Havoc* (vars: A.Names), NEW;
	(** havoc vars в конце текущего пути *)
		VAR n: Node;
	BEGIN
		n := NewNode(havoc, p.Tip()); n.vars := vars; n.what := hOther; p.Push(n); INC(p.stamp)
	END Havoc;

	PROCEDURE (p: Program) HavocAt* (vars: A.Names; what: INTEGER; name: Str; line, col: INTEGER), NEW;
	(** havoc vars в конце текущего пути с происхождением (цикл, вызов) для печати *)
		VAR n: Node;
	BEGIN
		n := NewNode(havoc, p.Tip()); n.vars := vars; n.what := what; n.name := name; n.line := line; n.col := col;
		p.Push(n); INC(p.stamp)
	END HavocAt;

	PROCEDURE (p: Program) Assert* (goal, label: Str; line, col: INTEGER): Node, NEW;
	(** assert в конце текущего пути; номер — порядок выдачи *)
		VAR n: Node;
	BEGIN
		ASSERT(goal # NIL, 20);
		n := NewNode(assert, p.Tip()); n.term := goal; n.label := label; n.line := line; n.col := col;
		INC(p.asserts); n.id := p.asserts; INC(p.stamp);
		RETURN n
	END Assert;

	PROCEDURE (p: Program) Call* (pre, preLabels: A.Names; line, col: INTEGER; frame: A.Names; post: A.Names), NEW;
	(** вызов по контракту: assert каждого предусловия; havoc рамки; assume каждого постусловия *)
		VAR i: INTEGER; n: Node;
	BEGIN
		FOR i := 0 TO pre.len - 1 DO n := p.Assert(pre.Get(i), preLabels.Get(i), line, col) END;
		IF (frame # NIL) & (frame.len > 0) THEN p.Havoc(frame) END;
		FOR i := 0 TO post.len - 1 DO p.Assume(post.Get(i)) END
	END Call;

	PROCEDURE (p: Program) Mark* (): INTEGER, NEW;
	(** точка ветвления: текущая длина пути (для Choice) *)
	BEGIN
		RETURN p.np
	END Mark;

	PROCEDURE (p: Program) Reset* (mark: INTEGER), NEW;
	(** вернуть путь к точке Mark: следующие команды — новая ветвь выбора *)
	BEGIN
		ASSERT((mark >= 0) & (mark <= p.np), 20);
		p.np := mark
	END Reset;

	PROCEDURE PathAssumptions* (n: Node; out: A.Names);
	(** допущения пути от корня до n (без n, если это assert) в порядке пути, дописываются в out *)
		VAR k, i: INTEGER; m: Node; buf: POINTER TO ARRAY OF Str; nb: POINTER TO ARRAY OF Str;
	BEGIN
		NEW(buf, 16); k := 0;
		m := n; IF m.kind = assert THEN m := m.parent END;
		WHILE m # NIL DO
			IF m.kind = assume THEN
				IF k = LEN(buf^) THEN NEW(nb, 2 * k); FOR i := 0 TO k - 1 DO nb[i] := buf[i] END; buf := nb END;
				buf[k] := m.term; INC(k)
			END;
			m := m.parent
		END;
		WHILE k > 0 DO DEC(k); out.Add(buf[k]) END
	END PathAssumptions;

	PROCEDURE^ Wp (n: Node; b: ObvStr.Builder);

	PROCEDURE WpConj (n: Node; b: ObvStr.Builder);
	(* конъюнкция wp детей n; нет детей — true *)
		VAR i: INTEGER;
	BEGIN
		IF n.nk = 0 THEN b.Add("true")
		ELSIF n.nk = 1 THEN Wp(n.kids[0], b)
		ELSE
			b.Add("(and");
			FOR i := 0 TO n.nk - 1 DO b.Char(" "); Wp(n.kids[i], b) END;
			b.Char(")")
		END
	END WpConj;

	PROCEDURE Wp (n: Node; b: ObvStr.Builder);
	BEGIN
		CASE n.kind OF
		| assert: b.AddStr(n.term)
		| assume: b.Add("(=> "); b.AddStr(n.term); b.Char(" "); WpConj(n, b); b.Char(")")
		| root, havoc: WpConj(n, b)	(* SSA: константы свободны, общезначимость = квантор всеобщности *)
		END
	END Wp;

	PROCEDURE (p: Program) WP* (): Str, NEW;
	(** слабейшее предусловие всей программы (true в начале): общезначимо, если все проверки верны *)
		VAR b: ObvStr.Builder;
	BEGIN
		b := ObvStr.NewBuilder(); WpConj(p.root, b);
		RETURN b.Done()
	END WP;

	PROCEDURE Indent (b: ObvStr.Builder; d: INTEGER);
	BEGIN
		WHILE d > 0 DO b.Add("  "); DEC(d) END
	END Indent;

	PROCEDURE^ DumpKids (n: Node; b: ObvStr.Builder; d: INTEGER);

	PROCEDURE DumpNode (n: Node; b: ObvStr.Builder; d: INTEGER);
		VAR i: INTEGER;
	BEGIN
		Indent(b, d);
		CASE n.kind OF
		| assume: b.Add("assume "); b.AddStr(n.term); b.Char(0AX)
		| havoc:
			b.Add("havoc");
			IF n.what # hOther THEN
				b.Add(" [");
				CASE n.what OF
				| hLoop: b.Add("loop")
				| hCall: b.Add("call")
				| hImported: b.Add("imported call")
				| hIndirect: b.Add("indirect call")
				| hMethod: b.Add("method call")
				| hAbstract: b.Add("abstract call")
				END;
				IF n.name # NIL THEN b.Char(" "); b.AddStr(n.name) END;
				b.Char(" "); b.Int(n.line); b.Char(":"); b.Int(n.col); b.Char("]")
			END;
			FOR i := 0 TO n.vars.len - 1 DO b.Char(" "); b.AddStr(n.vars.Get(i)) END; b.Char(0AX)
		| assert:
			b.Add("assert #"); b.Int(n.id); b.Char(" "); b.Int(n.line); b.Char(":"); b.Int(n.col); b.Char(" ");
			b.AddStr(n.label); b.Add(": "); b.AddStr(n.term); b.Char(0AX)
		END;
		IF n.kind # assert THEN DumpKids(n, b, d) END
	END DumpNode;

	PROCEDURE DumpKids (n: Node; b: ObvStr.Builder; d: INTEGER);
	(* сначала проверки этой точки, затем продолжение (одно — в строку, несколько — choice) *)
		VAR i, conts, k: INTEGER;
	BEGIN
		conts := 0;
		FOR i := 0 TO n.nk - 1 DO
			IF n.kids[i].kind = assert THEN DumpNode(n.kids[i], b, d) ELSE INC(conts) END
		END;
		IF conts = 1 THEN
			FOR i := 0 TO n.nk - 1 DO IF n.kids[i].kind # assert THEN DumpNode(n.kids[i], b, d) END END
		ELSIF conts > 1 THEN
			Indent(b, d); b.Add("choice {"); b.Char(0AX); k := 0;
			FOR i := 0 TO n.nk - 1 DO
				IF n.kids[i].kind # assert THEN
					IF k > 0 THEN Indent(b, d); b.Add("} or {"); b.Char(0AX) END;
					DumpNode(n.kids[i], b, d + 1); INC(k)
				END
			END;
			Indent(b, d); b.Char("}"); b.Char(0AX)
		END
	END DumpKids;

	PROCEDURE (p: Program) Dump* (b: ObvStr.Builder; d: INTEGER), NEW;
	(** печать программы с отступом d (для --dump-ivl) *)
	BEGIN
		DumpKids(p.root, b, d)
	END Dump;

END ObvIvl.
