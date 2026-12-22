MODULE ObvSexp;
(** S-выражения SMT-LIB (smt.py: _parse_sexprs, _sexpr_to_str): разбор текста
	в дерево и печать обратно. Атом — строка без пробелов и скобок; список —
	Node с kids. Нужны ступеням проверки объектных инвариантов и Reach
	(ADR 0007) и шаблону триггера _field_read_pattern. *)

	IMPORT ObvStr, A := ObvAst;

	TYPE
		Str = ObvStr.Str;
		Builder = ObvStr.Builder;
		Node* = POINTER TO RECORD
			atom-: Str;	(** # NIL: атом *)
			kids-: A.List	(** of Node, у списка *)
		END;

	PROCEDURE Atom* (s: Str): Node;
		VAR n: Node;
	BEGIN
		NEW(n); n.atom := s; n.kids := NIL;
		RETURN n
	END Atom;

	PROCEDURE AtomS* (IN s: ARRAY OF CHAR): Node;
	BEGIN
		RETURN Atom(ObvStr.New(s))
	END AtomS;

	PROCEDURE List* (): Node;
		VAR n: Node;
	BEGIN
		NEW(n); n.atom := NIL; n.kids := A.NewList();
		RETURN n
	END List;

	PROCEDURE (n: Node) Add* (x: Node), NEW;
	BEGIN
		n.kids.Add(x)
	END Add;

	PROCEDURE (n: Node) Len* (): INTEGER, NEW;
	BEGIN
		IF n.kids = NIL THEN RETURN 0 END;
		RETURN n.kids.len
	END Len;

	PROCEDURE (n: Node) Kid* (i: INTEGER): Node, NEW;
	BEGIN
		RETURN n.kids.Get(i)(Node)
	END Kid;

	PROCEDURE (n: Node) Is* (IN s: ARRAY OF CHAR): BOOLEAN, NEW;
	(** атом s *)
	BEGIN
		RETURN (n.atom # NIL) & (n.atom^ = s)
	END Is;

	PROCEDURE (n: Node) HeadIs* (IN s: ARRAY OF CHAR): BOOLEAN, NEW;
	(** список, первый элемент — атом s (node[:1] == [s]) *)
	BEGIN
		RETURN (n.kids # NIL) & (n.kids.len > 0) & n.Kid(0).Is(s)
	END HeadIs;

	PROCEDURE L2* (a, b: Node): Node;
		VAR n: Node;
	BEGIN
		n := List(); n.Add(a); n.Add(b);
		RETURN n
	END L2;

	PROCEDURE L3* (a, b, c: Node): Node;
		VAR n: Node;
	BEGIN
		n := List(); n.Add(a); n.Add(b); n.Add(c);
		RETURN n
	END L3;

	PROCEDURE Parse* (IN text: ARRAY OF CHAR): A.List;
	(** _parse_sexprs: узлы верхнего уровня; лишняя ")" пропускается, незакрытые списки теряются *)
		VAR stack: A.List; i, j: INTEGER; top, n: Node;
	BEGIN
		stack := A.NewList(); stack.Add(List()); i := 0;
		WHILE (i < LEN(text)) & (text[i] # 0X) DO
			IF text[i] = "(" THEN stack.Add(List()); INC(i)
			ELSIF text[i] = ")" THEN
				IF stack.len > 1 THEN n := stack.Pop()(Node); top := stack.Get(stack.len - 1)(Node); top.Add(n) END;
				INC(i)
			ELSIF ObvStr.IsSpace(text[i]) THEN INC(i)
			ELSE
				j := i;
				WHILE (j < LEN(text)) & (text[j] # 0X) & (text[j] # "(") & (text[j] # ")") & ~ObvStr.IsSpace(text[j]) DO INC(j) END;
				top := stack.Get(stack.len - 1)(Node); top.Add(Atom(ObvStr.Sub(text, i, j - i)));
				i := j
			END
		END;
		RETURN stack.Get(0)(Node).kids
	END Parse;

	PROCEDURE ParseOne* (IN text: ARRAY OF CHAR): Node;
	(** первый узел или NIL *)
		VAR l: A.List;
	BEGIN
		l := Parse(text);
		IF l.len = 0 THEN RETURN NIL END;
		RETURN l.Get(0)(Node)
	END ParseOne;

	PROCEDURE Print* (n: Node; b: Builder);
		VAR i: INTEGER;
	BEGIN
		IF n.atom # NIL THEN b.AddStr(n.atom)
		ELSE
			b.Char("(");
			FOR i := 0 TO n.kids.len - 1 DO
				IF i > 0 THEN b.Char(" ") END;
				Print(n.Kid(i), b)
			END;
			b.Char(")")
		END
	END Print;

	PROCEDURE ToStr* (n: Node): Str;
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); Print(n, b);
		RETURN b.Done()
	END ToStr;

	PROCEDURE Equal* (a, b: Node): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF (a.atom # NIL) OR (b.atom # NIL) THEN RETURN (a.atom # NIL) & (b.atom # NIL) & (a.atom^ = b.atom^) END;
		IF a.kids.len # b.kids.len THEN RETURN FALSE END;
		FOR i := 0 TO a.kids.len - 1 DO
			IF ~Equal(a.Kid(i), b.Kid(i)) THEN RETURN FALSE END
		END;
		RETURN TRUE
	END Equal;

	PROCEDURE Mentions* (n: Node; IN name: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		IF n.atom # NIL THEN RETURN n.atom^ = name END;
		FOR i := 0 TO n.kids.len - 1 DO
			IF Mentions(n.Kid(i), name) THEN RETURN TRUE END
		END;
		RETURN FALSE
	END Mentions;

	PROCEDURE Subst* (n: Node; IN v: ARRAY OF CHAR; t: Node): Node;
	(** _subst: атомы v заменены на t *)
		VAR r: Node; i: INTEGER;
	BEGIN
		IF n.atom # NIL THEN
			IF n.atom^ = v THEN RETURN t END;
			RETURN n
		END;
		r := List();
		FOR i := 0 TO n.kids.len - 1 DO r.Add(Subst(n.Kid(i), v, t)) END;
		RETURN r
	END Subst;

END ObvSexp.
