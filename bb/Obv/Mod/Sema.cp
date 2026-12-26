MODULE ObvSema;
(** Семантический анализ модуля (semantics.py, analyze_module): импорт по
	заглушкам и слою аннотаций, константы, типы, переменные, подъём
	вложенных процедур, сигнатуры и локальные объявления, спецификационные
	функции и помощники, контракты, инварианты типов, модуля, объектов,
	призрачные поля владения и эффекты (изменяемые глобальные, память, куча).
	Первая ошибка — ObvTypes.err (как первое исключение Python). *)

	IMPORT ObvStr, ObvMap, ObvErrors, A := ObvAst, T := ObvTypes, C := ObvSemCore, ObvScopes, ObvRoles,
		ObvStubs, ObvHelpers, ObvO7Parse, ObvFormal;

	TYPE
		Str = ObvStr.Str;
		Map = ObvMap.Map;
		Builder = ObvStr.Builder;

		InvariantInfo* = POINTER TO RECORD
			record*: T.Record;
			procName*, paramName*: Str;
			proc*: C.ProcInfo;
			predicates*: A.List;
			line*, col*: INTEGER
		END;

		ObjectInvariant* = POINTER TO RECORD
			typeName*: Str;
			ptype*: T.Pointer;
			expr*: A.Expr;
			line*, col*: INTEGER;
			clientAllocatable*: BOOLEAN;
			packed*: BOOLEAN;	(** TASK.md 16 (13.5): pack/unpack — призрачный флаг closed, инвариант у закрытых объектов *)
			reads*: Map	(** packed: поля self, которые читает инвариант (окна по полю: запись в другие поля без Unpack) *)
		END;

		GhostSpec = POINTER TO RECORD
			tname, fname, oname: Str; links, roots: A.Names; line, col: INTEGER
		END;

		GhostOwner* = POINTER TO RECORD
			typeName*, field*, ownerName*: Str;
			ptype*, owner*: T.Pointer;
			record*: T.Record;
			links*, roots*: A.Names;
			line*, col*: INTEGER
		END;

		SigRec = POINTER TO RECORD name: Str; params: A.List; ret: A.TypeExpr; line: INTEGER END;
		DefRec = POINTER TO RECORD args: A.Names; body: A.Expr; line: INTEGER END;
		ScriptRec = POINTER TO RECORD s: Str END;

		PrivateField* = POINTER TO RECORD record*: T.Record; name*: Str END;

		Lemma* = POINTER TO RECORD	(** lemma: Name(params): формула (10.1) — доказывается Z3 или Lean, затем аксиома *)
			name*: Str;
			params*: A.List;	(** of T.Param *)
			body*: A.Expr;
			line*: INTEGER;
			script*: Str;	(** lean: Name: тактики; NIL — нет *)
			imported*: BOOLEAN	(** из заглушки (открытая задача 6): доказана модулем-источником — допущение, не отчёт *)
		END;

		ImportInvariant* = POINTER TO RECORD	(** инвариант импортного модуля, видимый клиенту (formal-module.md, раздел 18) *)
			expr*: A.Expr;	(** над именами M.x клиента *)
			vars*: A.Names;	(** импортные переменные M.x, которые он упоминает *)
			trusted*: BOOLEAN
		END;

		ModuleInfo* = POINTER TO RECORD
			name*, filename*: Str;
			constants*, types*, globals*, procs*: Map;
			procOrder*: A.Names;
			moduleBody*: C.ProcInfo;
			closeBody*: A.List;	(** --dialect cp: операторы CLOSE (A.Module.close) — для ObvModInv; NIL — нет *)
			imports*: A.Names;
			typeInvariants*: A.List;	(** InvariantInfo в порядке объявления *)
			invariantProcs*: Map;	(** имя -> InvariantInfo *)
			specFunctions*: Map;	(** C.SpecFunction *)
			helperProcs*: Map;
			importedVars*: Map;
			opaqueImports*: Map;
			unsupported*: Map;
			importedRecords*: A.List;
			stubNotes*: A.List;	(** T.Name *)
			moduleInvariants*, globalInvariants*: A.List;
			trustedInvariants*: A.List;	(** подсписок globalInvariants (те же узлы): Formal.ModuleInvTrusted — телом модуля не доказываются (раздел 18) *)
			importInvariants*: A.List;	(** of ImportInvariant: (*@ exported invariant *) заглушек импорта — клиент предполагает (раздел 18) *)
			exportedInvariant*: BOOLEAN;	(** часть инварианта видна клиентам ((*@ exported invariant *) в .def): он проверяется
				и перед импортным вызовом с контрактом — чужой код может вызвать код клиента (раздел 18) *)
			exportedInvs*: A.List;	(** выражения (*@ exported invariant *): их конъюнкты Vc проверяет перед импортом всегда *)
			trusted*: A.Names;	(** допущения на доверии (свои и импортные) — печатаются в сводке и JSON "trusted" *)
			objectInvariants*: A.List;
			privateFields*: A.List;
			ghostOwners*: A.List;
			stubGhosts*: Map;	(** ключи полей кучи (FieldKey) призрачных полей заглушек ((*@ ghost field T.f *)) -> T.Name имя поля *)
			stubInitFields*: Map;	(** ключи полей кучи (FieldKey) полей f- заглушек с (*@ init field T.f: W1, W2 *) -> T.Name "W1,W2" *)
			callbackGlobals*: Map;	(** свои глобальные, которые пишет код, доступный чужому коду (экспорт, методы, процедуры-значения,
				транзитивно); NIL — не вычислено. Процедуры только тела модуля (bodyOnly) обратный вызов не достаёт *)
			adrTaken*: Map;	(** --dialect cp: переменные (не куча), чей адрес берётся SYSTEM.ADR — их может писать чужой код (п. 39) *)
			lemmas*: A.List	(** of Lemma в порядке объявления (10.1) *)
		END;

		IsProc = POINTER TO RECORD (ObvScopes.IsProc) names: Map END;
		Escapes = POINTER TO RECORD (ObvScopes.Visitor)
			m: ModuleInfo; proc: C.ProcInfo; out: Map
		END;
		GhostUse = POINTER TO RECORD (ObvScopes.Visitor) names: Map END;
		AdrVis = POINTER TO RECORD (ObvScopes.Visitor) m: ModuleInfo; proc: C.ProcInfo; out: Map END;

		IMeth = POINTER TO RECORD	(* ResolveImportedMethods *)
			mi: ModuleInfo;	(* globals, importedVars, types — для DesignatorType *)
			p: C.ProcInfo;	(* NIL — тело модуля *)
			procs, imported, kinds, done: Map;	(* свои процедуры, импортные (псевдопроцедуры T_M), "L.T_M" -> open/closed *)
			m: A.Module; loader: ObvStubs.Loader	(* заглушки неимпортированных модулей (база импортного типа, тип поля) *)
		END;

	VAR
		cvModule: A.List;
		impMethods: Map;	(* "L.T_M" -> T.Name open/closed: вид привязки методов импортных типов (ImportStubs) *)	(* глобальные и импортные переменные для LEN(x) в константах процедур (FirstPass) *)
		impGhosts: Map;	(* призрачные поля заглушек (ImportGhosts) *)
		specCopyOwn: BOOLEAN;	(* SpecCopy: контракт своей спецификации (InheritOwnContracts) — свободные имена модуля остаются *)
		impInit: Map;	(* поля инициализации заглушек (ImportGhosts) *)
		impInvs: A.List; impTrusted: A.Names;	(* инварианты импорта, видимые клиенту, и допущения на доверии (ImportInvariant, раздел 18) *)
		sourceSummary*: BOOLEAN;	(** --safety в CP (ObvCli.SafetySource): (*@ ensures *) исходника — итоговые постусловия, ADR 0012 п. 58 *)

	(* --- общее --------------------------------------------------------- *)

	PROCEDURE Ok (): BOOLEAN;
	BEGIN
		RETURN T.Ok()
	END Ok;

	PROCEDURE SetOf (IN a, b, c, d: ARRAY OF CHAR): Map;
		VAR s: Map;
	BEGIN
		s := C.NewSet(); s.Put(a, NIL); s.Put(b, NIL); s.Put(c, NIL); s.Put(d, NIL);
		RETURN s
	END SetOf;

	PROCEDURE TypeNames (types: Map): Map;
	(* set(types) | {"INTEGER", "BOOLEAN", "ADDRESS", "BYTE"} *)
		VAR s: Map;
	BEGIN
		s := C.NewSet(); C.InclKeys(s, types); C.InclKeys(s, SetOf("INTEGER", "BOOLEAN", "ADDRESS", "BYTE"));
		IF C.cpDialect THEN C.InclKeys(s, SetOf("SET", "CHAR", "LONGINT", "SHORTINT")); C.InclKeys(s, SetOf("SHORTCHAR", "REAL", "SHORTREAL", "BYTE")) END;
		RETURN s
	END TypeNames;

	PROCEDURE (p: IsProc) Is- (IN name: ARRAY OF CHAR): BOOLEAN;
	BEGIN
		RETURN p.names.Has(name)
	END Is;

	PROCEDURE ParseExpr (text: Str; line: INTEGER): A.Expr;
		VAR e: A.Expr; err: ObvErrors.Error;
	BEGIN
		ObvO7Parse.ParseSpecExpression(text, line, e, err);
		IF err # NIL THEN C.ParseErr(err); RETURN NIL END;
		RETURN e
	END ParseExpr;

	PROCEDURE RootIdent* (e: A.Expr): A.Ident;
	BEGIN
		LOOP
			IF e IS A.Field THEN e := e(A.Field).base
			ELSIF e IS A.Index THEN e := e(A.Index).base
			ELSIF e IS A.Deref THEN e := e(A.Deref).base
			ELSIF e IS A.TypeGuard THEN e := e(A.TypeGuard).base
			ELSE EXIT
			END
		END;
		IF e IS A.Ident THEN RETURN e(A.Ident) END;
		RETURN NIL
	END RootIdent;

	PROCEDURE SysVarArg* (e: A.Expr; OUT inner: A.Expr): INTEGER;
	(** --dialect cp: фактический VAR-параметр импортной процедуры или вызова через процедурную переменную, что не
		обозначение (ADR 0012 п. 35): 1 — NIL (флаг [nil]: писать некуда), 2 — SYSTEM.VAL(T, d) с обозначением d (пишет
		d — хавок всего корня d), 3 — SYSTEM.THISRECORD(…), SYSTEM.THISARRAY(a, n) или SYSTEM.VAL от не-обозначения (пишет память по адресу —
		хавок кучи и памяти); 0 — иное (ошибка). *)
		VAR c: A.CallExpr; n: Str;
	BEGIN
		inner := NIL;
		IF ~C.cpDialect THEN RETURN 0 END;
		IF e IS A.NilLit THEN RETURN 1 END;
		IF ~(e IS A.CallExpr) THEN RETURN 0 END;
		c := e(A.CallExpr);
		IF ~((c.callee IS A.Field) & (c.callee(A.Field).base IS A.Ident) & (c.callee(A.Field).base(A.Ident).name^ = "SYSTEM")) THEN
			RETURN 0
		END;
		n := c.callee(A.Field).name;
		IF (n^ = "THISRECORD") OR (n^ = "THISARRAY") THEN RETURN 3 END;
		IF (n^ = "VAL") & (c.args.len = 2) THEN
			IF RootIdent(c.args.Get(1)(A.Expr)) # NIL THEN inner := c.args.Get(1)(A.Expr); RETURN 2 END;
			RETURN 3
		END;
		RETURN 0
	END SysVarArg;

	PROCEDURE NilVarOk* (callee: C.ProcInfo): BOOLEAN;
	(** --dialect cp: NIL на месте VAR-параметра своей процедуры (флаг [nil]; без флага BlackBox не компилирует) —
		только если тело вызываемой пусто и контракта нет: параметр не читается и не пишется, разыменовать NIL-адрес
		нечем (Dev_devPtrInit.OutNil). Иначе — ошибка семантики, как прежде (доступы под охраной не моделируются) *)
	BEGIN
		RETURN C.cpDialect & (callee # NIL) & ~callee.isImported & ~callee.isModuleBody & ~callee.opaque
			& ((callee.body = NIL) OR (callee.body.len = 0))
			& ((callee.contract = NIL) OR ((callee.contract.requires = NIL) OR (callee.contract.requires.len = 0))
				& ((callee.contract.ensures = NIL) OR (callee.contract.ensures.len = 0)))
	END NilVarOk;

	(* --- слой аннотаций, призрачные поля -------------------------------- *)

	PROCEDURE FindDecl (decls: A.List; IN name: ARRAY OF CHAR): A.ProcDecl;
		VAR i: INTEGER; pd, hit: A.ProcDecl;
	BEGIN
		FOR i := 0 TO decls.len - 1 DO
			pd := decls.Get(i)(A.ProcDecl);
			IF pd.name^ = name THEN RETURN pd END;
			hit := FindDecl(pd.nested, name); IF hit # NIL THEN RETURN hit END
		END;
		RETURN NIL
	END FindDecl;

	PROCEDURE AttachLayerContracts (m: A.Module);
		VAR kept: A.List; i: INTEGER; blk: A.Annotation; pd: A.ProcDecl;
	BEGIN
		kept := A.NewList();
		FOR i := 0 TO m.annotations.len - 1 DO
			blk := m.annotations.Get(i)(A.Annotation);
			IF (blk.target = NIL) OR C.Has(blk.target^, ".") THEN kept.Add(blk)
			ELSE
				pd := FindDecl(m.procs, blk.target^);
				IF pd = NIL THEN T.FailB(C.Msg("annotation layer: no procedure ", blk.target, ""), blk.line, blk.col); RETURN END;
				pd.annotations.Add(blk)
			END
		END;
		m.annotations := kept
	END AttachLayerContracts;

	PROCEDURE IsLetter (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN (ch >= "A") & (ch <= "Z") OR (ch >= "a") & (ch <= "z")
	END IsLetter;

	PROCEDURE IsWordCh (ch: CHAR): BOOLEAN;
	BEGIN
		RETURN IsLetter(ch) OR (ch >= "0") & (ch <= "9") OR (ch = "_") OR (ch >= 0C0X) & (ch # 0D7X) & (ch # 0F7X)
	END IsWordCh;

	PROCEDURE Ws (IN s: ARRAY OF CHAR; VAR i: INTEGER);
	BEGIN
		WHILE ObvStr.IsSpace(s[i]) DO INC(i) END
	END Ws;

	PROCEDURE Ws1 (IN s: ARRAY OF CHAR; VAR i: INTEGER): BOOLEAN;
	BEGIN
		IF ~ObvStr.IsSpace(s[i]) THEN RETURN FALSE END;
		Ws(s, i); RETURN TRUE
	END Ws1;

	PROCEDURE Lit (IN s: ARRAY OF CHAR; VAR i: INTEGER; IN w: ARRAY OF CHAR; ignoreCase: BOOLEAN): BOOLEAN;
		VAR k: INTEGER;
	BEGIN
		k := 0;
		WHILE (w[k] # 0X) & ((s[i + k] = w[k]) OR ignoreCase & (ObvStr.Lower(s[i + k]) = w[k])) DO INC(k) END;
		IF w[k] = 0X THEN INC(i, k); RETURN TRUE END;
		RETURN FALSE
	END Lit;

	PROCEDURE Name (IN s: ARRAY OF CHAR; VAR i: INTEGER; OUT n: Str): BOOLEAN;
	(* [A-Za-z][A-Za-z0-9_]* *)
		VAR from: INTEGER;
	BEGIN
		n := NIL;
		IF ~IsLetter(s[i]) THEN RETURN FALSE END;
		from := i; INC(i);
		WHILE IsLetter(s[i]) OR (s[i] >= "0") & (s[i] <= "9") OR (s[i] = "_") DO INC(i) END;
		n := ObvStr.Sub(s, from, i - from);
		RETURN TRUE
	END Name;

	PROCEDURE GhostMatch (IN s: ARRAY OF CHAR; g: GhostSpec): BOOLEAN;
	(* _GHOST_RE и разбор links/roots *)
		VAR i, j: INTEGER; kind: ARRAY 8 OF CHAR; n: Str; list: A.Names;
	BEGIN
		i := 0; Ws(s, i);
		IF ~(Lit(s, i, "ghost", FALSE) & Ws1(s, i) & Lit(s, i, "field", FALSE) & Ws1(s, i)) THEN RETURN FALSE END;
		IF ~Name(s, i, g.tname) OR (s[i] # ".") THEN RETURN FALSE END;
		INC(i); IF ~Name(s, i, g.fname) THEN RETURN FALSE END;
		Ws(s, i); IF s[i] # ":" THEN RETURN FALSE END; INC(i); Ws(s, i);
		IF ~Name(s, i, g.oname) THEN RETURN FALSE END;
		g.links := A.NewNames(); g.roots := A.NewNames();
		LOOP
			j := i;
			IF ~Ws1(s, j) THEN EXIT END;
			IF Lit(s, j, "links", FALSE) THEN kind := "links" ELSIF Lit(s, j, "roots", FALSE) THEN kind := "roots" ELSE EXIT END;
			Ws(s, j); IF s[j] # ":" THEN EXIT END; INC(j); Ws(s, j);
			IF kind = "links" THEN list := g.links ELSE list := g.roots END;
			IF ~Name(s, j, n) THEN EXIT END;
			list.Add(n); i := j;
			LOOP
				Ws(s, j); IF s[j] # "," THEN EXIT END; INC(j); Ws(s, j);
				IF ~Name(s, j, n) THEN EXIT END;
				list.Add(n); i := j
			END
		END;
		Ws(s, i);
		RETURN s[i] = 0X
	END GhostMatch;

	PROCEDURE GhostRecordExpr (m: A.Module; tname: Str): A.RecordType;
		VAR decls: Map; i: INTEGER; td: A.TypeDecl; x: ANYPTR; target: A.TypeExpr;
	BEGIN
		decls := ObvMap.New();
		FOR i := 0 TO m.types.len - 1 DO td := m.types.Get(i)(A.TypeDecl); decls.Put(td.name^, td) END;
		x := decls.Get(tname^);
		IF (x = NIL) OR ~(x(A.TypeDecl).type IS A.PointerType) THEN RETURN NIL END;
		target := x(A.TypeDecl).type(A.PointerType).target;
		IF target IS A.NamedType THEN
			x := decls.Get(target(A.NamedType).name^);
			IF x # NIL THEN target := x(A.TypeDecl).type ELSE target := NIL END
		END;
		IF (target # NIL) & (target IS A.RecordType) THEN RETURN target(A.RecordType) END;
		RETURN NIL
	END GhostRecordExpr;

	PROCEDURE (v: GhostUse) Visit- (e: A.Expr; isCallee: BOOLEAN);
	BEGIN
		IF Ok() & (e IS A.Field) & v.names.Has(e(A.Field).name^) THEN
			T.FailB(C.Msg("ghost field ", e(A.Field).name, " is used by program code"), e.line, e.col)
		END
	END Visit;

	PROCEDURE GhostUses (procs: A.List; v: GhostUse);
		VAR i: INTEGER; pd: A.ProcDecl;
	BEGIN
		FOR i := 0 TO procs.len - 1 DO
			pd := procs.Get(i)(A.ProcDecl);
			ObvScopes.VisitStmtExprs(pd.body, v); GhostUses(pd.nested, v)
		END
	END GhostUses;

	PROCEDURE InjectGhostFields (m: A.Module): A.List;
		VAR out, kept: A.List; i, j, k, first, oidx: INTEGER; blk: A.Annotation; g: GhostSpec; c: Str;
			rexpr: A.RecordType; b: Builder; odecl, td: A.TypeDecl; fd: A.FieldDecl; nt: A.NamedType;
			use: GhostUse; newTypes: A.List;
	BEGIN
		out := A.NewList(); kept := A.NewList();
		FOR i := 0 TO m.annotations.len - 1 DO
			blk := m.annotations.Get(i)(A.Annotation); c := blk.content;
			NEW(g);
			IF ~GhostMatch(c^, g) THEN
				k := 0; Ws(c^, k);
				IF Lit(c^, k, "ghost", FALSE) & Ws1(c^, k) & Lit(c^, k, "field", FALSE) & ~IsWordCh(c[k]) THEN
					T.FailS("malformed ghost field declaration (expected 'ghost field T.f: O links: l1, l2 roots: r1')", blk.line, blk.col);
					RETURN out
				END;
				kept.Add(blk)
			ELSE
				g.line := blk.line; g.col := blk.col;
				rexpr := GhostRecordExpr(m, g.tname);
				IF rexpr = NIL THEN
					T.FailB(C.Msg("ghost field: ", g.tname, " is not a pointer-to-record type of this module"), blk.line, blk.col);
					RETURN out
				END;
				FOR j := 0 TO rexpr.fields.len - 1 DO
					IF rexpr.fields.Get(j)(A.FieldDecl).name^ = g.fname^ THEN
						b := ObvStr.NewBuilder(); b.Add("ghost field "); b.AddStr(g.tname); b.Char("."); b.AddStr(g.fname);
						b.Add(": the record already has a field "); b.Repr(g.fname^); T.FailB(b, blk.line, blk.col);
						RETURN out
					END
				END;
				odecl := NIL; oidx := -1;
				FOR j := 0 TO m.types.len - 1 DO
					td := m.types.Get(j)(A.TypeDecl);
					IF (odecl = NIL) & (td.name^ = g.oname^) THEN odecl := td END;
					IF (oidx < 0) & (td.name^ = g.oname^) THEN oidx := j END
				END;
				IF (odecl # NIL) & (odecl.type IS A.PointerType) THEN
					first := -1;
					FOR j := 0 TO m.types.len - 1 DO
						td := m.types.Get(j)(A.TypeDecl);
						IF (first < 0) & ((td.name^ = g.tname^) OR (td.type = rexpr)) THEN first := j END
					END;
					IF oidx > first THEN
						newTypes := A.NewList();
						FOR j := 0 TO m.types.len - 1 DO
							IF j = first THEN newTypes.Add(odecl) END;
							IF m.types.Get(j) # odecl THEN newTypes.Add(m.types.Get(j)) END
						END;
						m.types := newTypes
					END
				END;
				NEW(nt); nt.name := g.oname; A.SetPos(nt, blk.line, blk.col);
				NEW(fd); fd.name := g.fname; fd.type := nt; fd.exported := FALSE; A.SetPos(fd, blk.line, blk.col);
				rexpr.fields.Add(fd);
				out.Add(g)
			END
		END;
		m.annotations := kept;
		IF out.len > 0 THEN
			NEW(use); use.names := C.NewSet();
			FOR i := 0 TO out.len - 1 DO C.Incl(use.names, out.Get(i)(GhostSpec).fname) END;
			ObvScopes.VisitStmtExprs(m.body, use);
			GhostUses(m.procs, use)
		END;
		RETURN out
	END InjectGhostFields;

	PROCEDURE ResolveGhostOwners (specs: A.List; types: Map): A.List;
		VAR out: A.List; i, j: INTEGER; g: GhostSpec; pt, ow: ANYPTR; rec: T.Record; f: T.Field; b: Builder;
			go: GhostOwner; nm: Str;
	BEGIN
		out := A.NewList();
		FOR i := 0 TO specs.len - 1 DO
			g := specs.Get(i)(GhostSpec);
			pt := types.Get(g.tname^); ow := types.Get(g.oname^);
			IF (ow = NIL) OR ~(ow IS T.Pointer) OR (ow(T.Pointer).target = NIL) THEN
				b := ObvStr.NewBuilder(); b.Add("ghost field "); b.AddStr(g.tname); b.Char("."); b.AddStr(g.fname);
				b.Add(": owner "); b.Repr(g.oname^); b.Add(" is not a pointer-to-record type of this module");
				T.FailB(b, g.line, g.col); RETURN out
			END;
			rec := pt(T.Pointer).target;
			FOR j := 0 TO g.links.len + g.roots.len - 1 DO
				IF j < g.links.len THEN nm := g.links.Get(j); f := rec.FieldOf(nm^)
				ELSE nm := g.roots.Get(j - g.links.len); f := ow(T.Pointer).target.FieldOf(nm^)
				END;
				IF ~Ok() THEN RETURN out END;
				IF (f = NIL) OR ~(f.type IS T.Pointer) OR (f.type(T.Pointer).target # rec) THEN
					b := ObvStr.NewBuilder(); b.Add("ghost field "); b.AddStr(g.tname); b.Char("."); b.AddStr(g.fname);
					IF j < g.links.len THEN b.Add(": link "); b.Repr(nm^); b.Add(" is not a field of type "); b.AddStr(g.tname)
					ELSE b.Add(": root "); b.Repr(nm^); b.Add(" is not a field of "); b.AddStr(g.oname); b.Add(" of type "); b.AddStr(g.tname)
					END;
					T.FailB(b, g.line, g.col); RETURN out
				END
			END;
			NEW(go); go.typeName := g.tname; go.field := g.fname; go.ownerName := g.oname;
			go.ptype := pt(T.Pointer); go.owner := ow(T.Pointer); go.record := rec; go.links := g.links; go.roots := g.roots;
			go.line := g.line; go.col := g.col; out.Add(go)
		END;
		RETURN out
	END ResolveGhostOwners;

	PROCEDURE PrivateFields (m: A.Module; types: Map): A.List;
		VAR out: A.List; i, j: INTEGER; td: A.TypeDecl; te: A.TypeExpr; r: ANYPTR; fd: A.FieldDecl; pf: PrivateField;
	BEGIN
		out := A.NewList();
		FOR i := 0 TO m.types.len - 1 DO
			td := m.types.Get(i)(A.TypeDecl); te := td.type; r := types.Get(td.name^);
			IF te IS A.PointerType THEN
				te := te(A.PointerType).target;
				IF (r # NIL) & (r IS T.Pointer) THEN r := r(T.Pointer).target ELSE r := NIL END
			END;
			IF (te IS A.RecordType) & (r # NIL) & (r IS T.Record) THEN
				FOR j := 0 TO te(A.RecordType).fields.len - 1 DO
					fd := te(A.RecordType).fields.Get(j)(A.FieldDecl);
					IF ~fd.exported THEN NEW(pf); pf.record := r(T.Record); pf.name := fd.name; out.Add(pf) END
				END
			END
		END;
		RETURN out
	END PrivateFields;

	(* --- обходы выражений ---------------------------------------------- *)

	PROCEDURE SpecExprCalls (e: A.Expr; out: Map);
	(** _spec_expr_calls *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.CallExpr DO
			IF e.callee IS A.Ident THEN C.Incl(out, e.callee(A.Ident).name) END;
			SpecExprCalls(e.callee, out);
			FOR i := 0 TO e.args.len - 1 DO SpecExprCalls(e.args.Get(i)(A.Expr), out) END
		| e: A.QuantExpr DO SpecExprCalls(e.domain, out); SpecExprCalls(e.body, out)
		| e: A.OldExpr DO SpecExprCalls(e.inner, out)
		| e: A.Field DO SpecExprCalls(e.base, out)
		| e: A.Index DO SpecExprCalls(e.base, out); SpecExprCalls(e.index, out)
		| e: A.BinOp DO SpecExprCalls(e.left, out); SpecExprCalls(e.right, out)
		| e: A.UnOp DO SpecExprCalls(e.operand, out)
		ELSE
		END
	END SpecExprCalls;

	PROCEDURE IterExprCalls (e: A.Expr; out: A.List);
	(** _iter_expr_calls: вызовы в e, вызов раньше вложенных *)
		VAR i: INTEGER; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN END;
		WITH e: A.OldExpr DO IterExprCalls(e.inner, out)
		| e: A.Field DO IterExprCalls(e.base, out)
		| e: A.Deref DO IterExprCalls(e.base, out)
		| e: A.TypeGuard DO IterExprCalls(e.base, out)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); IterExprCalls(se.first, out);
				IF se.last # NIL THEN IterExprCalls(se.last, out) END
			END
		| e: A.Index DO IterExprCalls(e.base, out); IterExprCalls(e.index, out)
		| e: A.UnOp DO IterExprCalls(e.operand, out)
		| e: A.BinOp DO IterExprCalls(e.left, out); IterExprCalls(e.right, out)
		| e: A.CallExpr DO
			out.Add(e);
			IF ~(e.callee IS A.Ident) & ~(e.callee IS A.Field) THEN IterExprCalls(e.callee, out) END;
			FOR i := 0 TO e.args.len - 1 DO IterExprCalls(e.args.Get(i)(A.Expr), out) END
		ELSE
		END
	END IterExprCalls;

	PROCEDURE StmtExprs (s: A.Stmt; out: A.List);
	(** _stmt_exprs *)
		VAR i: INTEGER;
	BEGIN
		WITH s: A.Assign DO out.Add(s.value)
		| s: A.Assert DO out.Add(s.cond)
		| s: A.While DO out.Add(s.cond)
		| s: A.Repeat DO out.Add(s.cond)
		| s: A.If DO FOR i := 0 TO s.branches.len - 1 DO out.Add(s.branches.Get(i)(A.IfBranch).cond) END
		| s: A.Return DO IF s.value # NIL THEN out.Add(s.value) END
		ELSE
		END
	END StmtExprs;

	(* --- помощники спецификаций ---------------------------------------- *)

	PROCEDURE Clauses (blk: A.Annotation): A.List;
	BEGIN
		RETURN C.SplitAnnotation(blk)
	END Clauses;

	PROCEDURE AnnotationSpecExprs (m: A.Module): A.List;
		VAR out, cls, sts: A.List; i, j, k: INTEGER; pd: A.ProcDecl; cl: C.RawClause; e: A.Expr; n: Str;
			args: A.Names; err: ObvErrors.Error; s: ANYPTR; ann: A.LoopAnnotation;
	BEGIN
		out := A.NewList();
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			FOR j := 0 TO pd.annotations.len - 1 DO
				cls := Clauses(pd.annotations.Get(j)(A.Annotation)); IF ~Ok() THEN RETURN out END;
				FOR k := 0 TO cls.len - 1 DO
					cl := cls.Get(k)(C.RawClause);
					IF ((cl.keyword^ = "requires") OR (cl.keyword^ = "ensures")) & (cl.text^ # "") THEN
						e := ParseExpr(cl.text, cl.line); IF ~Ok() THEN RETURN out END;
						out.Add(e)
					ELSIF cl.keyword^ = "definition" THEN
						ObvO7Parse.ParseSpecDefinition(cl.text, cl.line, n, args, e, err);
						IF err # NIL THEN C.ParseErr(err); RETURN out END;
						out.Add(e)
					END
				END
			END;
			sts := ObvScopes.AllStmts(pd.body);
			FOR j := 0 TO sts.len - 1 DO
				s := sts.Get(j); ann := NIL;
				IF s IS A.While THEN ann := s(A.While).loopAnnotation ELSIF s IS A.Repeat THEN ann := s(A.Repeat).loopAnnotation
					ELSIF s IS A.For THEN ann := s(A.For).loopAnnotation
					END;
				IF ann # NIL THEN
					out.AddAll(ann.invariants);
					IF ann.variant # NIL THEN out.Add(ann.variant) END
				END
			END
		END;
		RETURN out
	END AnnotationSpecExprs;

	PROCEDURE AddCalls (e: A.Expr; procs, except, helpers: Map);
	(* helpers |= (calls(e) & procs) - except *)
		VAR calls: Map; i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		calls := C.NewSet(); SpecExprCalls(e, calls);
		FOR i := 0 TO calls.Slots() - 1 DO
			IF calls.At(i, k, v, x) & procs.Has(k^) & ~except.Has(k^) THEN helpers.Put(k^, NIL) END
		END
	END AddCalls;

	PROCEDURE DropBadHelpers (helperNames, procs: Map);
	(* --dialect cp: функция, вызванная в ASSERT, — помощник спецификаций, только если её форма допустима
		(ObvHelpers.Analyze); иначе (циклы по CHAR, массивы ...) она остаётся обычной процедурой: вызов в
		ASSERT — обычный вызов, а предусловие с ним контрактный режим не выразит (процедура SKIPPED) *)
		VAR changed: BOOLEAN; i: INTEGER; sorted: A.Names; p: C.ProcInfo; hi: ObvHelpers.HelperInfo; e: ObvErrors.Error;
	BEGIN
		REPEAT
			changed := FALSE; sorted := C.SortedKeys(helperNames);
			FOR i := 0 TO sorted.len - 1 DO
				p := procs.Get(sorted.Get(i)^)(C.ProcInfo);
				IF p.ret # NIL THEN
					e := T.err; hi := ObvHelpers.Analyze(p, helperNames, p.consts);
					IF ~Ok() THEN T.SetErr(e); IF helperNames.Delete(sorted.Get(i)^) THEN changed := TRUE END END
				END
			END
		UNTIL ~changed
	END DropBadHelpers;

	PROCEDURE FindHelperProcedures (m: A.Module; procs: Map; assertsMakeHelpers: BOOLEAN): Map;
		VAR hasContract, helpers, calls: Map; i, j, k, q: INTEGER; pd: A.ProcDecl; cls, exprs, sts, se: A.List;
			cl: C.RawClause; n: Str; args: A.Names; e: A.Expr; err: ObvErrors.Error; s: ANYPTR; changed: BOOLEAN;
			key: ObvMap.Key; v: ANYPTR; x: LONGINT;
	BEGIN
		hasContract := C.NewSet(); helpers := C.NewSet();
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			FOR j := 0 TO pd.annotations.len - 1 DO
				cls := Clauses(pd.annotations.Get(j)(A.Annotation)); IF ~Ok() THEN RETURN helpers END;
				FOR k := 0 TO cls.len - 1 DO
					cl := cls.Get(k)(C.RawClause);
					IF (cl.keyword^ = "requires") OR (cl.keyword^ = "ensures") THEN C.Incl(hasContract, pd.name)
					ELSIF cl.keyword^ = "definition" THEN
						ObvO7Parse.ParseSpecDefinition(cl.text, cl.line, n, args, e, err);
						IF err # NIL THEN C.ParseErr(err); RETURN helpers END;
						IF procs.Has(n^) THEN C.Incl(helpers, n) END
					END
				END
			END
		END;
		exprs := AnnotationSpecExprs(m); IF ~Ok() THEN RETURN helpers END;
		FOR i := 0 TO exprs.len - 1 DO AddCalls(exprs.Get(i)(A.Expr), procs, hasContract, helpers) END;
		IF assertsMakeHelpers THEN
			FOR i := 0 TO m.procs.len - 1 DO
				sts := ObvScopes.AllStmts(m.procs.Get(i)(A.ProcDecl).body);
				FOR j := 0 TO sts.len - 1 DO
					s := sts.Get(j);
					IF s IS A.Assert THEN AddCalls(s(A.Assert).cond, procs, hasContract, helpers) END
				END
			END
		END;
		REPEAT
			changed := FALSE;
			FOR i := 0 TO m.procs.len - 1 DO
				pd := m.procs.Get(i)(A.ProcDecl);
				IF helpers.Has(pd.name^) THEN
					sts := ObvScopes.AllStmts(pd.body);
					FOR j := 0 TO sts.len - 1 DO
						se := A.NewList(); StmtExprs(sts.Get(j)(A.Stmt), se);
						FOR k := 0 TO se.len - 1 DO
							calls := C.NewSet(); SpecExprCalls(se.Get(k)(A.Expr), calls);
							FOR q := 0 TO calls.Slots() - 1 DO
								IF calls.At(q, key, v, x) & procs.Has(key^) & ~helpers.Has(key^) & ~hasContract.Has(key^)
									& (procs.Get(key^)(C.ProcInfo).ret # NIL) THEN
									helpers.Put(key^, NIL); changed := TRUE
								END
							END
						END
					END
				END
			END
		UNTIL ~changed;
		RETURN helpers
	END FindHelperProcedures;

	PROCEDURE NameList (n: A.Names): Str;
	(* ", ".join(repr(x) for x in n) *)
		VAR b: Builder; i: INTEGER;
	BEGIN
		b := ObvStr.NewBuilder();
		FOR i := 0 TO n.len - 1 DO IF i > 0 THEN b.Add(", ") END; b.Repr(n.Get(i)^) END;
		RETURN b.Done()
	END NameList;

	PROCEDURE VisitSpec (name: Str; functions, deps, state: Map);
		VAR st: LONGINT; fn: C.SpecFunction; d: A.Names; i: INTEGER;
	BEGIN
		IF ~Ok() THEN RETURN END;
		IF ~state.GetInt(name^, st) THEN st := 0 END;
		IF st = 2 THEN RETURN END;
		IF st = 1 THEN
			fn := functions.Get(name^)(C.SpecFunction);
			T.FailB(C.Msg("recursive specification function ", name, " is not supported (recursion needs 'measure:' on every function of its cycle)"), fn.line, fn.col); RETURN
		END;
		state.PutInt(name^, 1);
		d := C.SortedKeys(deps.Get(name^)(Map));
		FOR i := 0 TO d.len - 1 DO VisitSpec(d.Get(i), functions, deps, state) END;
		state.PutInt(name^, 2)
	END VisitSpec;

	PROCEDURE CheckRecPositions (e: A.Expr; fn: C.SpecFunction; banned: BOOLEAN);
	(* 10.2: рекурсивный вызов — не в условии (ITE, левая часть &, OR, ->) и не под квантором: условия пути
		проверки меры не должны зависеть от самой функции *)
		VAR i: INTEGER; op: Str;
	BEGIN
		IF (e = NIL) OR ~Ok() THEN RETURN END;
		WITH e: A.CallExpr DO
			IF (e.callee IS A.Ident) & fn.cycle.Has(e.callee(A.Ident).name^) & banned THEN
				T.FailB(C.Msg("recursive call of ", e.callee(A.Ident).name, " in a condition, an argument of itself or under a quantifier is not supported"), e.line, e.col);
				RETURN
			END;
			IF (e.callee IS A.Ident) & fn.cycle.Has(e.callee(A.Ident).name^) THEN	(* F(F(x)), F(G(x)): мера аргумента опиралась бы на цикл *)
				FOR i := 0 TO e.args.len - 1 DO CheckRecPositions(e.args.Get(i)(A.Expr), fn, TRUE) END
			ELSIF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "ITE") & (e.args.len = 3) THEN
				CheckRecPositions(e.args.Get(0)(A.Expr), fn, TRUE);
				CheckRecPositions(e.args.Get(1)(A.Expr), fn, banned); CheckRecPositions(e.args.Get(2)(A.Expr), fn, banned)
			ELSE
				FOR i := 0 TO e.args.len - 1 DO CheckRecPositions(e.args.Get(i)(A.Expr), fn, banned) END
			END
		| e: A.BinOp DO
			op := e.op;
			IF (op^ = "&") OR (op^ = "|") OR (op^ = "OR") OR (op^ = "->") THEN CheckRecPositions(e.left, fn, TRUE)
			ELSE CheckRecPositions(e.left, fn, banned)
			END;
			CheckRecPositions(e.right, fn, banned)
		| e: A.UnOp DO CheckRecPositions(e.operand, fn, banned)
		| e: A.QuantExpr DO CheckRecPositions(e.domain, fn, TRUE); CheckRecPositions(e.body, fn, TRUE)
		| e: A.Index DO CheckRecPositions(e.base, fn, banned); CheckRecPositions(e.index, fn, banned)
		| e: A.Field DO CheckRecPositions(e.base, fn, banned)
		| e: A.OldExpr DO CheckRecPositions(e.inner, fn, banned)
		ELSE
		END
	END CheckRecPositions;

	PROCEDURE CollectSpecFunctions (m: A.Module; moduleNames, types, constants, helperStubs: Map): Map;
		VAR sigNames, defNames, helperDefNames: A.Names; sigs, defs, hdefs, functions, typeNames, specNames, env, deps,
			state, allProcNames, imports, calls, dset, meas: Map;
			i, j, k: INTEGER; pd: A.ProcDecl; cls: A.List; cl: C.RawClause; blk: A.Annotation;
			name: Str; params: A.List; ret: A.TypeExpr; args: A.Names; body: A.Expr; err: ObvErrors.Error;
			sig: SigRec; def: DefRec; missing, extra: A.Names; b: Builder; fl, fc: INTEGER; prm: A.Param;
			pnames: A.Names; dup: BOOLEAN; pt, rt, bt: T.Type; infos: A.List; fn: C.SpecFunction; ownerB: Builder;
			key: ObvMap.Key; v: ANYPTR; x: LONGINT; tp: T.Param; first: BOOLEAN; sorted, cn: A.Names; reach, cyc: Map; allMeas: BOOLEAN;

		PROCEDURE Reach (n: Str; deps, out: Map);
			VAR ks: A.Names; q: INTEGER; y: ANYPTR;
		BEGIN
			y := deps.Get(n^); IF y = NIL THEN RETURN END;
			ks := C.Keys(y(Map));
			FOR q := 0 TO ks.len - 1 DO
				IF ~out.Has(ks.Get(q)^) THEN C.Incl(out, ks.Get(q)); Reach(ks.Get(q), deps, out) END
			END
		END Reach;

		PROCEDURE SameNames (a, b: A.Names): BOOLEAN;
			VAR q: INTEGER;
		BEGIN
			IF a.len # b.len THEN RETURN FALSE END;
			FOR q := 0 TO a.len - 1 DO IF a.Get(q)^ # b.Get(q)^ THEN RETURN FALSE END END;
			RETURN TRUE
		END SameNames;

	BEGIN
		functions := ObvMap.New(); meas := ObvMap.New();
		sigs := ObvMap.New(); defs := ObvMap.New(); hdefs := ObvMap.New();
		allProcNames := C.NewSet();
		FOR i := 0 TO m.procs.len - 1 DO C.Incl(allProcNames, m.procs.Get(i)(A.ProcDecl).name) END;
		imports := C.NewSet(); FOR i := 0 TO m.imports.len - 1 DO C.Incl(imports, m.imports.Get(i)) END;
		typeNames := TypeNames(types);
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			FOR j := 0 TO pd.annotations.len - 1 DO
				blk := pd.annotations.Get(j)(A.Annotation);
				cls := Clauses(blk); IF ~Ok() THEN RETURN functions END;
				FOR k := 0 TO cls.len - 1 DO
					cl := cls.Get(k)(C.RawClause);
					IF cl.keyword^ = "function" THEN
						ObvO7Parse.ParseSpecSignature(cl.text, cl.line, name, params, ret, err);
						IF err # NIL THEN C.ParseErr(err); RETURN functions END;
						IF sigs.Has(name^) THEN
							T.FailB(C.Msg("duplicate specification function signature ", name, ""), cl.line, 1); RETURN functions
						END;
						IF moduleNames.Has(name^) OR C.Reserved(name^) OR C.SpecReserved(name^) OR imports.Has(name^)
							OR allProcNames.Has(name^) THEN
							T.FailB(C.Msg("specification function ", name, " collides with a module identifier"), cl.line, 1);
							RETURN functions
						END;
						NEW(sig); sig.name := name; sig.params := params; sig.ret := ret; sig.line := cl.line;
						sigs.Put(name^, sig)
					ELSIF cl.keyword^ = "measure" THEN
						ObvO7Parse.ParseSpecDefinition(cl.text, cl.line, name, args, body, err);
						IF err # NIL THEN C.ParseErr(err); RETURN functions END;
						IF meas.Has(name^) THEN T.FailB(C.Msg("duplicate measure for ", name, ""), cl.line, 1); RETURN functions END;
						NEW(def); def.args := args; def.body := body; def.line := cl.line; meas.Put(name^, def)
					ELSIF cl.keyword^ = "definition" THEN
						ObvO7Parse.ParseSpecDefinition(cl.text, cl.line, name, args, body, err);
						IF err # NIL THEN C.ParseErr(err); RETURN functions END;
						IF defs.Has(name^) OR hdefs.Has(name^) THEN
							T.FailB(C.Msg("duplicate specification function definition ", name, ""), cl.line, 1); RETURN functions
						END;
						NEW(def); def.args := args; def.body := body; def.line := cl.line;
						IF helperStubs.Has(name^) THEN hdefs.Put(name^, def) ELSE defs.Put(name^, def) END
					END
				END
			END
		END;
		missing := A.NewNames(); extra := A.NewNames();
		sigNames := C.Keys(sigs); defNames := C.Keys(defs);
		FOR i := 0 TO sigNames.len - 1 DO IF ~defs.Has(sigNames.Get(i)^) THEN missing.Add(sigNames.Get(i)) END END;
		FOR i := 0 TO defNames.len - 1 DO IF ~sigs.Has(defNames.Get(i)^) THEN extra.Add(defNames.Get(i)) END END;
		IF (missing.len > 0) OR (extra.len > 0) THEN
			C.Sort(missing); C.Sort(extra);
			b := ObvStr.NewBuilder(); b.Add("specification function declarations are incomplete: ");
			IF missing.len > 0 THEN b.Add("missing definition for "); b.AddStr(NameList(missing)) END;
			IF extra.len > 0 THEN
				IF missing.len > 0 THEN b.Add("; ") END;
				b.Add("definition without signature for "); b.AddStr(NameList(extra))
			END;
			IF sigNames.len > 0 THEN fl := sigs.Get(sigNames.Get(0)^)(SigRec).line; fc := 1
			ELSIF defNames.len > 0 THEN fl := defs.Get(defNames.Get(0)^)(DefRec).line; fc := 1
			ELSE fl := 1; fc := 1
			END;
			T.FailB(b, fl, fc); RETURN functions
		END;
		FOR i := 0 TO sigNames.len - 1 DO
			sig := sigs.Get(sigNames.Get(i)^)(SigRec); def := defs.Get(sig.name^)(DefRec);
			pnames := A.NewNames();
			FOR j := 0 TO sig.params.len - 1 DO pnames.Add(sig.params.Get(j)(A.Param).name) END;
			IF ~SameNames(pnames, def.args) THEN
				T.FailB(C.Msg("definition of specification function ", sig.name,
					" must use the same parameter names and order as its signature"), sig.line, 1);
				RETURN functions
			END;
			dup := FALSE; FOR j := 0 TO pnames.len - 1 DO IF pnames.Index(pnames.Get(j)^) # j THEN dup := TRUE END END;
			IF dup THEN T.FailB(C.Msg("duplicate parameter name in specification function ", sig.name, ""), sig.line, 1); RETURN functions END;
			params := A.NewList();
			FOR j := 0 TO sig.params.len - 1 DO
				prm := sig.params.Get(j)(A.Param);
				IF prm.byVar THEN
					T.FailB(C.Msg("specification function ", sig.name, " may not have VAR parameters"), prm.line, prm.col);
					RETURN functions
				END;
				IF C.Reserved(prm.name^) THEN
					T.FailB(C.Msg("specification parameter ", prm.name, " shadows a reserved identifier"), prm.line, prm.col);
					RETURN functions
				END;
				ownerB := ObvStr.NewBuilder(); ownerB.Add("spec."); ownerB.AddStr(sig.name); ownerB.Char("."); ownerB.AddStr(prm.name);
				pt := C.ResolveTypeExpr(prm.type, types, constants, TRUE, ownerB.Done(), NIL); IF ~Ok() THEN RETURN functions END;
				IF ~(T.IsPrimKind(pt, T.int) OR T.IsPrimKind(pt, T.bool)) & ~((pt IS T.Array) & ((pt(T.Array).elem.kind = T.int) OR (pt(T.Array).elem.kind = T.char))) THEN
					T.FailS("specification helper parameters must be INTEGER, BOOLEAN, or an array of INTEGER or CHAR", prm.line, prm.col);
					RETURN functions
				END;
				params.Add(T.NewParam(prm.name, pt, FALSE, prm.line, prm.col))
			END;
			ownerB := ObvStr.NewBuilder(); ownerB.Add("spec."); ownerB.AddStr(sig.name); ownerB.Add(".result");
			rt := C.ResolveTypeExpr(sig.ret, types, constants, FALSE, ownerB.Done(), NIL); IF ~Ok() THEN RETURN functions END;
			IF ~(T.IsPrimKind(rt, T.int) OR T.IsPrimKind(rt, T.bool)) THEN
				T.FailS("specification helpers must return INTEGER or BOOLEAN", sig.line, 1); RETURN functions
			END;
			NEW(fn); fn.name := sig.name; fn.params := params; fn.ret := rt; fn.body := def.body; fn.line := sig.line; fn.col := 1;
			fn.kind := C.S("ghost"); fn.derivedText := C.S("");
			functions.Put(sig.name^, fn)
		END;
		FOR i := 0 TO helperStubs.Slots() - 1 DO
			IF helperStubs.At(i, key, v, x) THEN
				fn := v(C.SpecFunction);
				IF functions.Has(key^) THEN
					T.FailB(C.Msg("specification function ", fn.name, " collides with a module identifier"), fn.line, fn.col);
					RETURN functions
				END;
				functions.Put(key^, fn)
			END
		END;
		FOR i := 0 TO hdefs.Slots() - 1 DO
			IF hdefs.At(i, key, v, x) THEN
				def := v(DefRec); fn := helperStubs.Get(key^)(C.SpecFunction);
				pnames := A.NewNames(); FOR j := 0 TO fn.params.len - 1 DO pnames.Add(fn.params.Get(j)(T.Param).name) END;
				IF ~SameNames(def.args, pnames) THEN
					T.FailB(C.Msg("explicit definition of helper ", fn.name, " must use the same parameter names and order as the procedure"), def.line, 1);
					RETURN functions
				END;
				fn.body := def.body; fn.explicit := TRUE
			END
		END;
		specNames := C.NewSet(); C.InclKeys(specNames, functions);
		FOR i := 0 TO functions.Slots() - 1 DO
			IF functions.At(i, key, v, x) THEN
				fn := v(C.SpecFunction);
				IF fn.body # NIL THEN
					FOR j := 0 TO fn.params.len - 1 DO
						tp := fn.params.Get(j)(T.Param);
						IF specNames.Has(tp.name^) THEN
							b := C.Msg("parameter ", tp.name, " of specification function "); b.Repr(fn.name^);
							b.Add(" collides with a specification function"); T.FailB(b, tp.line, tp.col); RETURN functions
						END
					END;
					dset := C.NewSet(); FOR j := 0 TO fn.params.len - 1 DO C.Incl(dset, fn.params.Get(j)(T.Param).name) END;
					C.InclKeys(dset, constants);
					C.CheckContractExpr(fn.body, dset, C.NewSet(), FALSE, FALSE, C.Cat("definition of ", fn.name^), typeNames,
						FALSE, functions);
					IF ~Ok() THEN RETURN functions END;
					env := ObvMap.New();
					FOR j := 0 TO constants.Slots() - 1 DO
						IF constants.At(j, key, v, x) THEN env.Put(key^, v(C.ConstValue).type) END
					END;
					FOR j := 0 TO fn.params.len - 1 DO tp := fn.params.Get(j)(T.Param); env.Put(tp.name^, tp.type) END;
					bt := C.InferSpecType(fn.body, env, functions, C.Cat("definition of ", fn.name^)); IF ~Ok() THEN RETURN functions END;
					IF ~C.SpecSameType(fn.ret, bt) THEN
						b := C.Msg("definition of ", fn.name, " has type "); T.Ref(bt, b); b.Add(", expected "); T.Ref(fn.ret, b);
						T.FailB(b, fn.line, fn.col); RETURN functions
					END
				END
			END
		END;
		deps := ObvMap.New();
		FOR i := 0 TO functions.Slots() - 1 DO
			IF functions.At(i, key, v, x) THEN
				fn := v(C.SpecFunction); dset := C.NewSet();
				IF fn.body # NIL THEN
					calls := C.NewSet(); SpecExprCalls(fn.body, calls);
					FOR j := 0 TO calls.Slots() - 1 DO
						IF calls.At(j, key, v, x) & specNames.Has(key^) THEN dset.Put(key^, NIL) END
					END
				END;
				deps.Put(fn.name^, dset)
			END
		END;
		FOR i := 0 TO meas.Slots() - 1 DO
			IF meas.At(i, key, v, x) THEN
				def := v(DefRec);
				IF ~functions.Has(key^) OR (functions.Get(key^)(C.SpecFunction).kind^ # "ghost") THEN
					T.FailB(C.Msg("measure for ", C.S(key^), ": not a specification function declared with 'function:'"), def.line, 1);
					RETURN functions
				END;
				fn := functions.Get(key^)(C.SpecFunction);
				pnames := A.NewNames(); FOR j := 0 TO fn.params.len - 1 DO pnames.Add(fn.params.Get(j)(T.Param).name) END;
				IF ~SameNames(def.args, pnames) THEN
					T.FailB(C.Msg("measure of ", fn.name, " must use the same parameter names and order as its signature"), def.line, 1);
					RETURN functions
				END;
				dset := C.NewSet(); FOR j := 0 TO fn.params.len - 1 DO C.Incl(dset, fn.params.Get(j)(T.Param).name) END;
				C.InclKeys(dset, constants);
				C.CheckContractExpr(def.body, dset, C.NewSet(), FALSE, FALSE, C.Cat("measure of ", fn.name^), typeNames, FALSE, functions);
				IF ~Ok() THEN RETURN functions END;
				env := ObvMap.New();
				FOR j := 0 TO constants.Slots() - 1 DO
					IF constants.At(j, key, v, x) THEN env.Put(key^, v(C.ConstValue).type) END
				END;
				FOR j := 0 TO fn.params.len - 1 DO tp := fn.params.Get(j)(T.Param); env.Put(tp.name^, tp.type) END;
				bt := C.InferSpecType(def.body, env, functions, C.Cat("measure of ", fn.name^)); IF ~Ok() THEN RETURN functions END;
				IF ~T.IsPrimKind(bt, T.int) THEN T.FailB(C.Msg("measure of ", fn.name, " must be INTEGER"), def.line, 1); RETURN functions END;
				calls := C.NewSet(); SpecExprCalls(def.body, calls);
				IF calls.Has(fn.name^) THEN T.FailB(C.Msg("measure of ", fn.name, " must not call the function itself"), def.line, 1); RETURN functions END;
				fn.measure := def.body
			END
		END;
		(* 10.2, 13.9: цикл графа зависимостей (сильно связная компонента), у каждой функции которого есть мера, —
			рекурсивные определения (define-fun-rec / define-funs-rec) с проверкой меры по каждому вызову цикла *)
		reach := ObvMap.New(); sorted := C.SortedKeys(functions);
		FOR i := 0 TO sorted.len - 1 DO
			dset := C.NewSet(); Reach(sorted.Get(i), deps, dset); reach.Put(sorted.Get(i)^, dset)
		END;
		FOR i := 0 TO sorted.len - 1 DO
			fn := functions.Get(sorted.Get(i)^)(C.SpecFunction); dset := reach.Get(fn.name^)(Map);
			IF dset.Has(fn.name^) THEN
				cyc := C.NewSet(); allMeas := TRUE;
				FOR j := 0 TO sorted.len - 1 DO
					IF dset.Has(sorted.Get(j)^) & reach.Get(sorted.Get(j)^)(Map).Has(fn.name^) THEN
						C.Incl(cyc, sorted.Get(j));
						IF functions.Get(sorted.Get(j)^)(C.SpecFunction).measure = NIL THEN allMeas := FALSE END
					END
				END;
				IF allMeas THEN fn.recursive := TRUE; fn.cycle := cyc END
			END
		END;
		FOR i := 0 TO sorted.len - 1 DO
			fn := functions.Get(sorted.Get(i)^)(C.SpecFunction);
			IF fn.recursive THEN
				dset := deps.Get(fn.name^)(Map); cn := C.Keys(fn.cycle);
				FOR j := 0 TO cn.len - 1 DO IF dset.Delete(cn.Get(j)^) THEN END END;
				CheckRecPositions(fn.body, fn, FALSE); IF ~Ok() THEN RETURN functions END
			END
		END;
		state := ObvMap.New(); sorted := C.SortedKeys(functions);
		FOR i := 0 TO sorted.len - 1 DO VisitSpec(sorted.Get(i), functions, deps, state) END;
		RETURN functions
	END CollectSpecFunctions;

	PROCEDURE ^ CollectLemmas (m: A.Module; moduleNames, types, constants, spec, procs: Map): A.List;

	PROCEDURE StubLemmas (m: A.Module; types, constants, specs: Map): A.List;
	(* ObvStubs.lemmaHook (открытая задача 6): леммы заглушки (ObvStubGen переносит экспортные Formal.Lemma) — imported;
		каждая ещё и функция спецификаций R_P(params): BOOLEAN с телом-формулой: экземпляр L.P(args) клиента (ObvFormal) —
		призрачное допущение R_P(args) *)
		VAR l: A.List; i: INTEGER; lm: Lemma; fn: C.SpecFunction;
	BEGIN
		l := CollectLemmas(m, C.NewSet(), types, constants, specs, ObvMap.New()); IF ~Ok() THEN RETURN l END;
		FOR i := 0 TO l.len - 1 DO
			lm := l.Get(i)(Lemma); lm.imported := TRUE;
			NEW(fn); fn.name := lm.name; fn.params := lm.params; fn.ret := T.boolT; fn.body := lm.body; fn.line := lm.line; fn.col := 1;
			fn.kind := C.S("ghost"); fn.derivedText := C.S(""); fn.imported := TRUE; specs.Put(lm.name^, fn)
		END;
		RETURN l
	END StubLemmas;

	PROCEDURE StubSpecs (m: A.Module; types, constants: Map): Map;
	(* ObvStubs.specHook: функции спецификаций заглушки (ObvStubGen переносит туда функции Formal.Pure) *)
	BEGIN
		RETURN CollectSpecFunctions(m, C.NewSet(), types, constants, ObvMap.New())
	END StubSpecs;

	PROCEDURE CollectLemmas (m: A.Module; moduleNames, types, constants, spec, procs: Map): A.List;
	(* lemma: Name(params): формула и lean: Name: тактики (10.1) *)
		VAR out: A.List; scripts: Map; i, j, k, c: INTEGER; pd: A.ProcDecl; cls, params: A.List; cl: C.RawClause; name: Str;
			body: A.Expr; err: ObvErrors.Error; lm: Lemma; prm: A.Param; pt, bt: T.Type; ownerB: Builder; allowed, env, typeNames: Map;
			key: ObvMap.Key; v: ANYPTR; x: LONGINT; t: Str; names: Map; sr: ScriptRec;

		PROCEDURE Trim (IN z: ARRAY OF CHAR; from, to: INTEGER): Str;
		BEGIN
			WHILE (from < to) & (z[from] <= " ") DO INC(from) END;
			WHILE (to > from) & (z[to - 1] <= " ") DO DEC(to) END;
			RETURN ObvStr.Sub(z, from, to - from)
		END Trim;

	BEGIN
		out := A.NewList(); scripts := ObvMap.New(); names := ObvMap.New(); typeNames := TypeNames(types);
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			FOR j := 0 TO pd.annotations.len - 1 DO
				cls := Clauses(pd.annotations.Get(j)(A.Annotation)); IF ~Ok() THEN RETURN out END;
				FOR k := 0 TO cls.len - 1 DO
					cl := cls.Get(k)(C.RawClause);
					IF cl.keyword^ = "lemma" THEN
						ObvO7Parse.ParseSpecLemma(cl.text, cl.line, name, params, body, err);
						IF err # NIL THEN C.ParseErr(err); RETURN out END;
						IF names.Has(name^) THEN T.FailB(C.Msg("duplicate lemma ", name, ""), cl.line, 1); RETURN out END;
						IF moduleNames.Has(name^) OR spec.Has(name^) OR procs.Has(name^) OR C.Reserved(name^) OR C.SpecReserved(name^) THEN
							T.FailB(C.Msg("lemma ", name, " collides with a module identifier"), cl.line, 1); RETURN out
						END;
						names.Put(name^, NIL);
						NEW(lm); lm.name := name; lm.body := body; lm.line := cl.line; lm.params := A.NewList(); lm.script := NIL;
						allowed := C.NewSet(); C.InclKeys(allowed, constants);
						env := ObvMap.New();
						FOR c := 0 TO constants.Slots() - 1 DO
							IF constants.At(c, key, v, x) THEN env.Put(key^, v(C.ConstValue).type) END
						END;
						FOR c := 0 TO params.len - 1 DO
							prm := params.Get(c)(A.Param);
							IF prm.byVar THEN T.FailB(C.Msg("lemma ", name, " may not have VAR parameters"), prm.line, prm.col); RETURN out END;
							IF spec.Has(prm.name^) OR allowed.Has(prm.name^) & ~constants.Has(prm.name^) THEN
								T.FailB(C.Msg("parameter ", prm.name, " of a lemma is declared twice or collides with a specification function"), prm.line, prm.col);
								RETURN out
							END;
							ownerB := ObvStr.NewBuilder(); ownerB.Add("lemma."); ownerB.AddStr(name); ownerB.Char("."); ownerB.AddStr(prm.name);
							pt := C.ResolveTypeExpr(prm.type, types, constants, TRUE, ownerB.Done(), NIL); IF ~Ok() THEN RETURN out END;
							IF ~(T.IsPrimKind(pt, T.int) OR T.IsPrimKind(pt, T.bool)) & ~((pt IS T.Array) & ((pt(T.Array).elem.kind = T.int) OR (pt(T.Array).elem.kind = T.char))) THEN
								T.FailS("lemma parameters must be INTEGER, BOOLEAN, or an array of INTEGER or CHAR", prm.line, prm.col); RETURN out
							END;
							lm.params.Add(T.NewParam(prm.name, pt, FALSE, prm.line, prm.col));
							C.Incl(allowed, prm.name); env.Put(prm.name^, pt)
						END;
						C.CheckContractExpr(body, allowed, C.NewSet(), FALSE, FALSE, C.Cat("lemma ", name^), typeNames, FALSE, spec);
						IF ~Ok() THEN RETURN out END;
						bt := C.InferSpecType(body, env, spec, C.Cat("lemma ", name^)); IF ~Ok() THEN RETURN out END;
						IF ~T.IsPrimKind(bt, T.bool) THEN T.FailB(C.Msg("lemma ", name, " must be a BOOLEAN formula"), cl.line, 1); RETURN out END;
						out.Add(lm)
					ELSIF cl.keyword^ = "lean" THEN
						t := cl.text; c := 0;
						WHILE (t[c] # 0X) & (t[c] # ":") DO INC(c) END;
						IF t[c] # ":" THEN T.FailS("lean clause must be 'lean: LemmaName: tactics'", cl.line, 1); RETURN out END;
						name := Trim(t^, 0, c);
						IF scripts.Has(name^) THEN T.FailB(C.Msg("duplicate lean proof for ", name, ""), cl.line, 1); RETURN out END;
						NEW(sr); sr.s := Trim(t^, c + 1, ObvStr.Len(t^)); scripts.Put(name^, sr)
					END
				END
			END
		END;
		FOR i := 0 TO scripts.Slots() - 1 DO
			IF scripts.At(i, key, v, x) THEN
				lm := NIL;
				FOR c := 0 TO out.len - 1 DO IF out.Get(c)(Lemma).name^ = key^ THEN lm := out.Get(c)(Lemma) END END;
				IF lm = NIL THEN T.FailB(C.Msg("lean proof for unknown lemma ", C.S(key^), ""), 1, 1); RETURN out END;
				lm.script := v(ScriptRec).s
			END
		END;
		RETURN out
	END CollectLemmas;

	PROCEDURE VisitHelper (name: Str; calls, procs, state: Map);
		VAR st: LONGINT; p: C.ProcInfo; d: A.Names; i: INTEGER; x: ANYPTR;
	BEGIN
		IF ~Ok() THEN RETURN END;
		IF ~state.GetInt(name^, st) THEN st := 0 END;
		IF st = 2 THEN RETURN END;
		IF st = 1 THEN
			p := procs.Get(name^)(C.ProcInfo);
			T.FailB(C.Msg("helper ", name, " is recursive (directly or through other helpers); helpers must terminate, use a WHILE loop with '(*@ decreases: V *)'"),
				p.line, p.col);
			RETURN
		END;
		state.PutInt(name^, 1);
		x := calls.Get(name^);
		IF x # NIL THEN
			d := C.SortedKeys(x(Map));
			FOR i := 0 TO d.len - 1 DO VisitHelper(d.Get(i), calls, procs, state) END
		END;
		state.PutInt(name^, 2)
	END VisitHelper;

	(* --- эффекты ------------------------------------------------------- *)

	PROCEDURE VariableType* (m: ModuleInfo; p: C.ProcInfo; name: Str): T.Type;
		VAR x: ANYPTR; i: INTEGER; prm: T.Param;
	BEGIN
		IF p # NIL THEN
			x := p.locals.Get(name^); IF x # NIL THEN RETURN x(C.VarInfo).type END;
			FOR i := 0 TO p.params.len - 1 DO
				prm := p.params.Get(i)(T.Param); IF prm.name^ = name^ THEN RETURN prm.type END
			END;
			x := p.outer.Get(name^); IF x # NIL THEN RETURN x(C.VarInfo).type END
		END;
		x := m.globals.Get(name^); IF x # NIL THEN RETURN x(C.VarInfo).type END;
		x := m.importedVars.Get(name^); IF x # NIL THEN RETURN x(C.VarInfo).type END;
		RETURN NIL
	END VariableType;

	PROCEDURE DesignatorType* (m: ModuleInfo; p: C.ProcInfo; e: A.Expr): T.Type;
		VAR base: T.Type; f: T.Field; x: ANYPTR;
	BEGIN
		WITH e: A.Ident DO RETURN VariableType(m, p, e.name)
		| e: A.Field DO
			base := DesignatorType(m, p, e.base); IF ~Ok() THEN RETURN NIL END;
			IF (base # NIL) & (base IS T.Pointer) THEN base := base(T.Pointer).target END;
			IF (base # NIL) & (base IS T.Record) THEN
				f := base(T.Record).FieldOf(e.name^);
				IF f # NIL THEN RETURN f.type END
			END;
			RETURN NIL
		| e: A.Index DO
			base := DesignatorType(m, p, e.base);
			IF (base # NIL) & (base IS T.Pointer) & (base(T.Pointer).arr # NIL) THEN base := base(T.Pointer).arr END;
			IF (base # NIL) & (base IS T.Array) THEN RETURN base(T.Array).elem END;
			RETURN NIL
		| e: A.Deref DO
			base := DesignatorType(m, p, e.base);
			IF (base # NIL) & (base IS T.Pointer) & (base(T.Pointer).arr # NIL) THEN RETURN base(T.Pointer).arr END;
			IF (base # NIL) & (base IS T.Pointer) THEN RETURN base(T.Pointer).target END;
			RETURN NIL
		| e: A.TypeGuard DO
			IF p # NIL THEN x := p.types.Get(e.typeName^) ELSE x := m.types.Get(e.typeName^) END;
			IF x = NIL THEN RETURN NIL END;
			RETURN x(T.Type)
		ELSE RETURN NIL
		END
	END DesignatorType;

	(* --- рамки кучи по полям (TASK.md 16.6, typestate.md 4.1) ------------------------------------------------ *)

	PROCEDURE DeclRec* (r: T.Record; IN name: ARRAY OF CHAR): T.Record;
	(* запись, в которой объявлено поле name (r или её предок) — как ObvVc.DeclaringRecord *)
		VAR i: INTEGER;
	BEGIN
		WHILE r # NIL DO
			FOR i := 0 TO r.fields.len - 1 DO IF r.fields.Get(i)(T.Field).name^ = name THEN RETURN r END END;
			r := r.base
		END;
		RETURN NIL
	END DeclRec;

	PROCEDURE FieldKey* (r: T.Record; IN name: ARRAY OF CHAR): Str;
	(* ключ рамки «поле name записи r в куче»: "$f:" + имя записи + "." + поле; "*" — все поля r *)
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add(C.fieldFramePrefix); b.AddStr(r.name); b.Char("."); b.Add(name);
		RETURN b.Done()
	END FieldKey;

	PROCEDURE RecordKeys* (r: T.Record; out: Map);
	(* все поля объекта типа r (и унаследованные): "R.*" для r и предков *)
	BEGIN
		WHILE r # NIL DO IF r.fields.len > 0 THEN C.Incl(out, FieldKey(r, "*")) END; r := r.base END
	END RecordKeys;

	PROCEDURE LocWalk (m: ModuleInfo; p: C.ProcInfo; e: A.Expr; rootT: T.Type; VAR t: T.Type; VAR rec: T.Record;
		VAR fld: Str; VAR inHeap, bad: BOOLEAN);
	(* от корня к листу: t — тип; (rec, fld) — последний вход в кучу (поле записи за указателем); NIL — целиком *)
		VAR f: T.Field; x: ANYPTR; dr: T.Record; i: INTEGER;
	BEGIN
		IF bad THEN RETURN END;
		WITH e: A.Ident DO t := rootT; rec := NIL; fld := NIL; inHeap := FALSE
		| e: A.Deref DO
			LocWalk(m, p, e.base, rootT, t, rec, fld, inHeap, bad); IF bad THEN RETURN END;
			IF (t # NIL) & (t IS T.Pointer) & (t(T.Pointer).arr = NIL) THEN rec := t(T.Pointer).target; fld := NIL; inHeap := TRUE; t := rec
			ELSIF (t # NIL) & (t IS T.Pointer) THEN rec := t(T.Pointer).target; fld := C.S(T.dataField); inHeap := TRUE; t := t(T.Pointer).arr
			ELSE bad := TRUE
			END
		| e: A.Field DO
			LocWalk(m, p, e.base, rootT, t, rec, fld, inHeap, bad); IF bad THEN RETURN END;
			IF (t # NIL) & (t IS T.Pointer) & (t(T.Pointer).arr = NIL) THEN t := t(T.Pointer).target; rec := NIL; fld := NIL; inHeap := TRUE END;
			IF (t = NIL) OR ~(t IS T.Record) THEN bad := TRUE; RETURN END;
			dr := DeclRec(t(T.Record), e.name^); IF dr = NIL THEN bad := TRUE; RETURN END;
			IF inHeap & (fld = NIL) THEN rec := dr; fld := e.name END;
			f := NIL; FOR i := 0 TO dr.fields.len - 1 DO IF dr.fields.Get(i)(T.Field).name^ = e.name^ THEN f := dr.fields.Get(i)(T.Field) END END;
			IF f = NIL THEN bad := TRUE; RETURN END;
			t := f.type
		| e: A.Index DO
			LocWalk(m, p, e.base, rootT, t, rec, fld, inHeap, bad); IF bad THEN RETURN END;
			IF (t # NIL) & (t IS T.Pointer) & (t(T.Pointer).arr # NIL) THEN
				rec := t(T.Pointer).target; fld := C.S(T.dataField); inHeap := TRUE; t := t(T.Pointer).arr
			END;
			IF (t # NIL) & (t IS T.Array) THEN t := t(T.Array).elem ELSE bad := TRUE END
		| e: A.TypeGuard DO
			LocWalk(m, p, e.base, rootT, t, rec, fld, inHeap, bad); IF bad THEN RETURN END;
			IF m = NIL THEN bad := TRUE; RETURN END;
			IF p # NIL THEN x := p.types.Get(e.typeName^) ELSE x := m.types.Get(e.typeName^) END;
			IF (x = NIL) OR ~(x IS T.Type) THEN bad := TRUE ELSE t := x(T.Type) END
		ELSE bad := TRUE
		END
	END LocWalk;

	PROCEDURE HeapLoc* (m: ModuleInfo; p: C.ProcInfo; e: A.Expr; rootT: T.Type; out: Map): BOOLEAN;
	(* обозначение в куче e (корень типа rootT): ключи полей, которые пишет присваивание e (FieldKey; для объекта
		целиком — RecordKeys) в out; FALSE — место не определить (вся куча) *)
		VAR t: T.Type; rec: T.Record; fld: Str; inHeap, bad: BOOLEAN;
	BEGIN
		t := NIL; rec := NIL; fld := NIL; inHeap := FALSE; bad := FALSE;
		LocWalk(m, p, e, rootT, t, rec, fld, inHeap, bad);
		IF bad OR ~inHeap OR (rec = NIL) THEN RETURN FALSE END;
		IF fld = NIL THEN RecordKeys(rec, out) ELSE C.Incl(out, FieldKey(rec, fld^)) END;
		RETURN TRUE
	END HeapLoc;

	PROCEDURE OnHeap* (m: ModuleInfo; p: C.ProcInfo; e: A.Expr): BOOLEAN;
		VAR base: T.Type;
	BEGIN
		WITH e: A.Ident DO RETURN FALSE
		| e: A.Deref DO RETURN TRUE
		| e: A.Field DO
			base := DesignatorType(m, p, e.base); IF ~Ok() THEN RETURN TRUE END;
			IF (base = NIL) OR (base IS T.Pointer) THEN RETURN TRUE END;
			RETURN OnHeap(m, p, e.base)
		| e: A.Index DO
			base := DesignatorType(m, p, e.base); IF ~Ok() THEN RETURN TRUE END;
			IF (base # NIL) & (base IS T.Pointer) THEN RETURN TRUE END;	(* p[i], p: POINTER TO ARRAY *)
			RETURN OnHeap(m, p, e.base)
		| e: A.TypeGuard DO RETURN OnHeap(m, p, e.base)
		ELSE RETURN TRUE
		END
	END OnHeap;

	PROCEDURE ResolveProcName* (m: ModuleInfo; name: Str; line, col: INTEGER): C.ProcInfo;
		VAR x: ANYPTR; i: INTEGER; alias: Str; p: C.ProcInfo; b: Builder;
	BEGIN
		x := m.procs.Get(name^); IF x # NIL THEN RETURN x(C.ProcInfo) END;
		i := 0; WHILE (name[i] # 0X) & (name[i] # ".") DO INC(i) END;
		IF name[i] = "." THEN
			alias := ObvStr.Sub(name^, 0, i);
			IF m.opaqueImports.Has(alias^) THEN
				p := C.NewProcInfo(name, line, col); p.isImported := TRUE; p.opaque := TRUE; p.sourceName := name;
				RETURN p
			END
		END;
		x := m.unsupported.Get(name^);
		IF x # NIL THEN
			b := ObvStr.NewBuilder(); b.Add("calls "); b.AddStr(name); b.Add(", which was skipped: "); b.AddStr(x(T.Name).s);
			T.FailB(b, line, col); RETURN NIL
		END;
		T.FailB(C.Msg("undefined procedure ", name, ""), line, col); RETURN NIL
	END ResolveProcName;

	PROCEDURE (v: AdrVis) Visit- (e: A.Expr; isCallee: BOOLEAN);
	(* SYSTEM.ADR(d), d — обозначение не в куче: корень d *)
		VAR c: A.CallExpr; d: A.Expr; root: A.Ident; heap: BOOLEAN; saved: ObvErrors.Error;
	BEGIN
		IF ~(e IS A.CallExpr) THEN RETURN END;
		c := e(A.CallExpr);
		IF (c.callee IS A.Field) & (c.callee(A.Field).base IS A.Ident) & (c.callee(A.Field).base(A.Ident).name^ = "SYSTEM")
			& (c.callee(A.Field).name^ = "ADR") & (c.args.len >= 1) THEN
			d := c.args.Get(0)(A.Expr); root := RootIdent(d);
			IF root # NIL THEN
				heap := FALSE;
				IF v.proc # NIL THEN saved := T.err; heap := OnHeap(v.m, v.proc, d); T.SetErr(saved) END;
				IF ~heap THEN v.out.Put(root.name^, NIL) END
			END
		END
	END Visit;

	PROCEDURE (v: Escapes) Visit- (e: A.Expr; isCallee: BOOLEAN);
		VAR x: ANYPTR;
	BEGIN
		IF ~isCallee & (e IS A.Ident) THEN
			x := v.m.procs.Get(e(A.Ident).name^);
			IF (x # NIL) & ~x(C.ProcInfo).isImported & (VariableType(v.m, v.proc, e(A.Ident).name) = NIL) THEN
				C.Incl(v.out, e(A.Ident).name)
			END
		END
	END Visit;

	PROCEDURE AddNew (dst, src: Map): BOOLEAN;
		VAR i: INTEGER; k: ObvMap.Key; v: ANYPTR; x: LONGINT; added: BOOLEAN;
	BEGIN
		added := FALSE;
		FOR i := 0 TO src.Slots() - 1 DO
			IF src.At(i, k, v, x) & ~dst.Has(k^) THEN dst.Put(k^, NIL); added := TRUE END
		END;
		RETURN added
	END AddNew;

	PROCEDURE ComputeEffects* (m: ModuleInfo);
		CONST callback = "$callback";	(* узел «чужой код зовёт обратно любую процедуру верхнего уровня»: одно ребро
			вместо рёбер ко всем процедурам (CtlExcel9 — 7176 методов: n² рёбер, анализ не заканчивался) *)
		VAR own, nodes: A.Names; adr: AdrVis; sysImp: BOOLEAN; direct, edges, varGlobal, modified: Map; directMemory, directHeap, importedNames, escaping: Map;
			i, j: INTEGER; pname: Str; p: C.ProcInfo; esc: Escapes; key: ObvMap.Key; v: ANYPTR; x: LONGINT;
			sts: A.List; changed: BOOLEAN; memW, heapW, mset, eset, cur, unk, foreign, directForeign, directAll, allW: Map; ks: A.Names;

		PROCEDURE SetAt (mm: Map; n: Str): Map;
		BEGIN
			RETURN mm.Get(n^)(Map)
		END SetAt;

		PROCEDURE InclWritable (dst: Map);
		(* CP: глобальные с экспортом * — их может писать чужой код (импортный без контракта, процедурное значение,
			метод без привязки); остальные пишут только процедуры модуля — они в рамке через рёбра вызовов *)
			VAR q: INTEGER; k2: ObvMap.Key; v2: ANYPTR; x2: LONGINT;
		BEGIN
			FOR q := 0 TO m.globals.Slots() - 1 DO
				IF m.globals.At(q, k2, v2, x2) & (v2 IS C.VarInfo) & (v2(C.VarInfo).writable OR ~C.cpDialect) THEN dst.Put(k2^, NIL) END
			END
		END InclWritable;

		PROCEDURE Shared (pn: Str; IN name: ARRAY OF CHAR): BOOLEAN;
		BEGIN
			RETURN m.globals.Has(name) OR m.procs.Get(pn^)(C.ProcInfo).outer.Has(name)
		END Shared;

		PROCEDURE InclAdr (dst: Map);
		(* глобальные под SYSTEM.ADR: адрес мог уйти чужому коду *)
			VAR q: INTEGER; k2: ObvMap.Key; v2: ANYPTR; x2: LONGINT;
		BEGIN
			IF m.adrTaken = NIL THEN RETURN END;
			FOR q := 0 TO m.adrTaken.Slots() - 1 DO
				IF m.adrTaken.At(q, k2, v2, x2) & m.globals.Has(k2^) THEN dst.Put(k2^, NIL) END
			END
		END InclAdr;

		PROCEDURE ProcOf (pn: Str): C.ProcInfo;
		BEGIN
			RETURN m.procs.Get(pn^)(C.ProcInfo)
		END ProcOf;

		PROCEDURE IndirectType (pn: Str; callee: A.Expr): T.Proc;
			VAR t: T.Type;
		BEGIN
			IF callee IS A.Ident THEN t := VariableType(m, ProcOf(pn), callee(A.Ident).name)
			ELSIF (callee IS A.Field) OR (callee IS A.Index) OR (callee IS A.Deref) OR (callee IS A.TypeGuard) THEN
				IF (callee IS A.Field) & (callee(A.Field).base IS A.Ident) & (callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
					RETURN NIL
				END;
				t := DesignatorType(m, ProcOf(pn), callee)
			ELSE RETURN NIL
			END;
			IF (t # NIL) & (t IS T.Proc) THEN RETURN t(T.Proc) END;
			RETURN NIL
		END IndirectType;

		PROCEDURE HeapAll (pn: Str);
		(* запись в кучу, место которой не сводится к полям: рамка — вся куча *)
		BEGIN
			C.Incl(directHeap, pn); C.Incl(directAll, pn)
		END HeapAll;

		PROCEDURE HeapWrite (pn: Str; target: A.Expr);
		(* присваивание обозначению в куче: поле записи за указателем (рамка по полям, typestate.md 4.1), иначе вся куча *)
			VAR root: A.Ident; saved: ObvErrors.Error;
		BEGIN
			C.Incl(directHeap, pn); root := RootIdent(target); saved := T.err;
			IF (root = NIL) OR ~HeapLoc(m, ProcOf(pn), target, VariableType(m, ProcOf(pn), root.name), SetAt(direct, pn)) THEN
				C.Incl(directAll, pn)
			END;
			T.SetErr(saved)
		END HeapWrite;

		PROCEDURE NoteNew (pn: Str; tgt: A.Expr);
		(* NEW(p): тег и поля нового объекта (запись p^ и её предки; у POINTER TO ARRAY — носитель) *)
			VAR t: T.Type; saved: ObvErrors.Error;
		BEGIN
			C.Incl(directHeap, pn); saved := T.err; t := DesignatorType(m, ProcOf(pn), tgt); T.SetErr(saved);
			IF (t # NIL) & (t IS T.Pointer) & (t(T.Pointer).target # NIL) THEN
				C.Incl(SetAt(direct, pn), C.S("$f:$tag")); RecordKeys(t(T.Pointer).target, SetAt(direct, pn))
			ELSE C.Incl(directAll, pn)
			END
		END NoteNew;

		PROCEDURE FrameFields (pn: Str; fr: Map);
		(* рамка заглушки: поля кучи (ObvSema.StubFrame) *)
			VAR q: INTEGER; k2: ObvMap.Key; v2: ANYPTR; x2: LONGINT;
		BEGIN
			FOR q := 0 TO fr.Slots() - 1 DO
				IF fr.At(q, k2, v2, x2) & C.IsFieldKey(k2^) THEN C.Incl(directHeap, pn); SetAt(direct, pn).Put(k2^, NIL) END
			END
		END FrameFields;

		PROCEDURE NoteWrite (pn: Str; target: A.Expr);
			VAR root: A.Ident; heap: BOOLEAN;
		BEGIN
			root := RootIdent(target);
			heap := OnHeap(m, ProcOf(pn), target); IF ~Ok() THEN RETURN END;
			IF (root # NIL) & Shared(pn, root.name^) & ~heap THEN C.Incl(SetAt(direct, pn), root.name) END;
			IF (root # NIL) & importedNames.Has(root.name^) & ~heap & ~C.cpDialect THEN	(* CP: экспорт * — запись разрешена *)
				T.FailB(C.Msg("imported variable ", root.name, " is read-only"), target.line, target.col); RETURN
			END;
			IF heap THEN HeapWrite(pn, target) END
		END NoteWrite;

		PROCEDURE NoteSysVarArg (pn: Str; actual: A.Expr): BOOLEAN;
		(* SysVarArg: NIL — ничего, VAL(T, d) — запись d, THISRECORD — память и куча *)
			VAR inner: A.Expr;
		BEGIN
			CASE SysVarArg(actual, inner) OF
			| 0: RETURN FALSE
			| 1:
			| 2: NoteWrite(pn, inner)
			| 3: C.Incl(directMemory, pn); HeapAll(pn)
			END;
			RETURN TRUE
		END NoteSysVarArg;

		PROCEDURE NoteMethod (pn: Str; args: A.List);
		(* --dialect cp: вызов метода без статической привязки — любая процедура модуля (переопределение),
			импортные переменные, куча и все аргументы-переменные (VAR неизвестен) *)
			VAR q: INTEGER; actual: A.Expr; saved: ObvErrors.Error; k2: ObvMap.Key; v2: ANYPTR; x2: LONGINT;
		BEGIN
			SetAt(edges, pn).Put(callback, NIL);	(* все процедуры верхнего уровня — через узел callback *)
			C.InclKeys(SetAt(direct, pn), importedNames); HeapAll(pn); IF sysImp THEN C.Incl(directMemory, pn) END;
			InclWritable(SetAt(direct, pn)); InclAdr(SetAt(direct, pn));	(* экспорт * пишут и другие модули *)
			FOR q := 0 TO args.len - 1 DO
				actual := args.Get(q)(A.Expr);
				IF RootIdent(actual) # NIL THEN saved := T.err; NoteWrite(pn, actual); T.SetErr(saved) END
			END
		END NoteMethod;

		PROCEDURE NoteCallback (pn: Str; callee: C.ProcInfo);
		(* --dialect cp: импортный код без контракта может звать обратно любую процедуру модуля (методы, крючки,
			процедурные переменные) — рамка как у непривязанного метода; ср. ObvVc.HavocImportedState *)
			VAR q: INTEGER; k2: ObvMap.Key; v2: ANYPTR; x2: LONGINT;
		BEGIN
			IF ~C.cpDialect OR ~callee.opaque & (callee.contract # NIL)
				& ((callee.contract.requires.len > 0) OR (callee.contract.ensures.len > 0)) THEN RETURN
			END;
			IF callee.noCallback THEN	(* не зовёт обратно (раздел 17): только память SYSTEM и адреса *)
				IF sysImp THEN C.Incl(directMemory, pn) END; InclAdr(SetAt(direct, pn)); RETURN
			END;
			SetAt(edges, pn).Put(callback, NIL);	(* все процедуры верхнего уровня — через узел callback *)
			InclWritable(SetAt(direct, pn));	(* экспорт *; прочие свои глобальные — через рёбра выше *)
			IF sysImp THEN C.Incl(directMemory, pn) END; InclAdr(SetAt(direct, pn))	(* память SYSTEM, переменные под SYSTEM.ADR (ADR 0012 п. 39) *)
		END NoteCallback;

		PROCEDURE CallRooted (e: A.Expr): BOOLEAN;
		(* CP: f()[i], f().x, f()^ — переменная в куче за указателем-результатом вызова (CtlC.VarRefInt(par[1])[0]) *)
			VAR sel: BOOLEAN;
		BEGIN
			sel := FALSE;
			LOOP
				IF e IS A.Field THEN e := e(A.Field).base
				ELSIF e IS A.Index THEN e := e(A.Index).base
				ELSIF e IS A.Deref THEN e := e(A.Deref).base
				ELSE EXIT
				END;
				sel := TRUE
			END;
			RETURN C.cpDialect & sel & (e IS A.CallExpr)
		END CallRooted;

		PROCEDURE ArgType (pn: Str; actual: A.Expr): T.Type;
		(* статический тип фактического параметра-обозначения; ошибка разбора типа — NIL *)
			VAR saved: ObvErrors.Error; at: T.Type; x: ANYPTR; cn: Str;
		BEGIN
			IF (actual IS A.CallExpr) & (actual(A.CallExpr).callee IS A.Ident) THEN	(* результат своей или импортной функции *)
				cn := actual(A.CallExpr).callee(A.Ident).name;
				IF VariableType(m, ProcOf(pn), cn) # NIL THEN RETURN NIL END;	(* охрана типа v(T) *)
				x := m.procs.Get(cn^);
				IF (x # NIL) & (x IS C.ProcInfo) THEN RETURN x(C.ProcInfo).ret END;
				RETURN NIL
			END;
			IF RootIdent(actual) = NIL THEN RETURN NIL END;
			saved := T.err; at := DesignatorType(m, ProcOf(pn), actual);
			IF ~Ok() THEN T.SetErr(saved); at := NIL END;
			RETURN at
		END ArgType;

		PROCEDURE ImplicitDeref (pn: Str; formal: T.Param; args: A.List; q: INTEGER): A.Expr;
		(* CP 8.1: указатель на месте формального параметра типа запись или массив разыменовывается неявно
			(Services.Is(view, ...), VAR buf: ARRAY OF BYTE <- p): фактический параметр заменяется на p^ *)
			VAR actual: A.Expr; at: T.Type; d: A.Deref;
		BEGIN
			actual := args.Get(q)(A.Expr);
			IF C.cpDialect & ((formal.type IS T.Record) OR (formal.type IS T.Array)) THEN
				at := ArgType(pn, actual);
				IF (at # NIL) & (at IS T.Pointer) & ((formal.type IS T.Record) & (at(T.Pointer).arr = NIL)
					OR (formal.type IS T.Array) & (at(T.Pointer).arr # NIL)) THEN
					NEW(d); d.base := actual; A.SetPos(d, actual.line, actual.col); args.Set(q, d); actual := d
				END
			END;
			RETURN actual
		END ImplicitDeref;

		PROCEDURE NoteIndirect (pn: Str; pt: T.Proc; args: A.List; line, col: INTEGER);
			VAR q: INTEGER; b: Builder; formal: T.Param; actual: A.Expr; k2: ObvMap.Key; v2: ANYPTR; x2: LONGINT;
		BEGIN
			IF args.len # pt.params.len THEN
				b := ObvStr.NewBuilder(); b.Add("procedure of type "); b.AddStr(pt.name); b.Add(" expects "); b.Int(pt.params.len);
				b.Add(" argument(s), got "); b.Int(args.len); T.FailB(b, line, col); RETURN
			END;
			FOR q := 0 TO escaping.Slots() - 1 DO
				IF escaping.At(q, k2, v2, x2) & (ProcOf(C.S(k2^)).parent = NIL) THEN SetAt(edges, pn).Put(k2^, NIL) END
			END;
			C.InclKeys(SetAt(direct, pn), importedNames);
			HeapAll(pn);
			IF C.cpDialect THEN	(* как ObvVc.ExecIndirectCall: процедура другого модуля, обратные вызовы, экспорт *, память *)
				InclWritable(SetAt(direct, pn)); IF sysImp THEN C.Incl(directMemory, pn) END; InclAdr(SetAt(direct, pn));
				SetAt(edges, pn).Put(callback, NIL)	(* все процедуры верхнего уровня — через узел callback *)
			END;
			FOR q := 0 TO args.len - 1 DO
				formal := pt.params.Get(q)(T.Param); actual := ImplicitDeref(pn, formal, args, q);
				IF formal.byVar THEN
					IF RootIdent(actual) = NIL THEN
						IF CallRooted(actual) THEN HeapAll(pn)	(* ObvVc: процедура пропускается с причиной *)
						ELSIF ~NoteSysVarArg(pn, actual) THEN T.FailS("a VAR argument must be a variable designator", actual.line, actual.col)
						END;
						IF ~Ok() THEN RETURN END
					ELSE NoteWrite(pn, actual); IF ~Ok() THEN RETURN END
					END
				END
			END
		END NoteIndirect;

		PROCEDURE NoteCall (pn: Str; callee: C.ProcInfo; args: A.List; line, col: INTEGER);
			VAR q: INTEGER; b: Builder; formal: T.Param; actual, inner: A.Expr; vargs: A.List; root: A.Ident; saved: ObvErrors.Error; heap: BOOLEAN;
				gn: Str; tg: A.TypeGuard; k2: ObvMap.Key; v2: ANYPTR; x2: LONGINT; at: T.Type;
		BEGIN
			IF (callee.isImported OR callee.opaque) & ~callee.noCallback THEN C.Incl(directForeign, pn) END;	(* nocallback вызывающей — FAIL *)
			IF callee.opaque THEN
				FOR q := 0 TO args.len - 1 DO
					actual := args.Get(q)(A.Expr);
					IF RootIdent(actual) # NIL THEN
						saved := T.err; NoteWrite(pn, actual); T.SetErr(saved)
					END
				END;
				C.InclKeys(SetAt(direct, pn), importedNames); HeapAll(pn);
				NoteCallback(pn, callee);
				RETURN
			END;
			IF args.len # callee.params.len THEN
				b := C.Msg("procedure ", callee.name, " expects "); b.Int(callee.params.len); b.Add(" argument(s), got ");
				b.Int(args.len); T.FailB(b, line, col); RETURN
			END;
			IF callee.dynSpec THEN	(* вызов метода по спецификации: рамка непривязанного метода; параметр-значение (и приёмник-указатель)
					вызов не пишет *)
				vargs := A.NewList();
				FOR q := 0 TO args.len - 1 DO IF callee.params.Get(q)(T.Param).byVar THEN vargs.Add(args.Get(q)) END END;
				IF callee.ownSpec & (callee.frame # NIL) THEN	(* спецификация с modifies (TASK.md 18): только заявленное —
						переопределения модуля проверены против неё (ObvVc.CheckSpecFrames), прочие доверены *)
					FOR q := 0 TO callee.frame.Slots() - 1 DO
						IF callee.frame.At(q, k2, v2, x2) & (m.globals.Has(k2^) OR importedNames.Has(k2^)) THEN SetAt(direct, pn).Put(k2^, NIL) END
					END;
					IF callee.frame.Has("$heap") THEN HeapAll(pn) END; FrameFields(pn, callee.frame);
					IF callee.frame.Has("$memory") & sysImp THEN C.Incl(directMemory, pn) END;
					FOR q := 0 TO vargs.len - 1 DO
						IF RootIdent(vargs.Get(q)(A.Expr)) # NIL THEN saved := T.err; NoteWrite(pn, vargs.Get(q)(A.Expr)); T.SetErr(saved) END
					END
				ELSE NoteMethod(pn, vargs)
				END
			ELSIF callee.isImported THEN
				IF callee.frame # NIL THEN	(* заглушка с modifies: только заявленное, без обратных вызовов *)
					FOR q := 0 TO importedNames.Slots() - 1 DO
						IF importedNames.At(q, k2, v2, x2) & callee.frame.Has(k2^) THEN SetAt(direct, pn).Put(k2^, NIL) END
					END;
					IF callee.frame.Has("$heap") THEN HeapAll(pn) END; FrameFields(pn, callee.frame);
					IF callee.frame.Has("$memory") & sysImp THEN C.Incl(directMemory, pn) END
				ELSE C.InclKeys(SetAt(direct, pn), importedNames); HeapAll(pn); NoteCallback(pn, callee)
				END
			ELSE C.Incl(SetAt(edges, pn), callee.name)
			END;
			FOR q := 0 TO args.len - 1 DO
				formal := callee.params.Get(q)(T.Param); actual := ImplicitDeref(pn, formal, args, q);
				IF C.cpDialect & formal.byVar & (actual IS A.CallExpr) & (actual(A.CallExpr).args.len = 1)
					& (RootIdent(actual(A.CallExpr).callee) # NIL) & (actual(A.CallExpr).args.Get(0) IS A.Ident) THEN
					(* d(T) на месте VAR-параметра: охрана типа (разбор не отличает её от вызова), ADR 0012 п. 49 *)
					gn := actual(A.CallExpr).args.Get(0)(A.Ident).name;
					IF (VariableType(m, ProcOf(pn), gn) = NIL) & ((ProcOf(pn) # NIL) & ProcOf(pn).types.Has(gn^) OR m.types.Has(gn^)) THEN
						NEW(tg); tg.base := actual(A.CallExpr).callee; tg.typeName := gn; A.SetPos(tg, actual.line, actual.col);
						args.Set(q, tg); actual := tg
					END
				END;
				IF formal.byVar & (RootIdent(actual) = NIL) & (callee.isImported OR (SysVarArg(actual, inner) >= 2)
					OR (SysVarArg(actual, inner) = 1) & NilVarOk(callee)) THEN
					(* своя процедура: VAL(T, d)/THISRECORD — временная переменная, ObvVc.SysTemps (ADR 0012 п. 41) *)
					IF CallRooted(actual) THEN HeapAll(pn)	(* ObvVc: процедура пропускается с причиной *)
					ELSIF ~NoteSysVarArg(pn, actual) THEN T.FailS("a VAR argument must be a variable designator", actual.line, actual.col)
					END;
					IF ~Ok() THEN RETURN END
				ELSIF formal.byVar & (RootIdent(actual) = NIL) & CallRooted(actual) THEN HeapAll(pn)
				ELSIF formal.byVar THEN
					root := RootIdent(actual);
					IF root = NIL THEN T.FailS("a VAR argument must be a variable designator", actual.line, actual.col); RETURN END;
					heap := OnHeap(m, ProcOf(pn), actual); IF ~Ok() THEN RETURN END;
					IF Shared(pn, root.name^) & ~heap THEN C.Incl(SetAt(varGlobal, pn), root.name) END;
					IF importedNames.Has(root.name^) & ~heap & ~C.cpDialect THEN
						T.FailB(C.Msg("imported variable ", root.name, " is read-only"), actual.line, actual.col); RETURN
					END;
					IF heap THEN HeapWrite(pn, actual) END
				ELSIF C.cpDialect & callee.isImported & (formal.type IS T.Pointer) & (formal.type(T.Pointer).arr # NIL) THEN
					(* массив на месте POINTER TO ARRAY (неявный адрес, привязки C): вызываемая может писать в него *)
					at := ArgType(pn, actual);
					IF (at # NIL) & (at IS T.Array) THEN NoteWrite(pn, actual); IF ~Ok() THEN RETURN END END
				END
			END
		END NoteCall;

		PROCEDURE GuardCall (owner: Str; call: A.CallExpr): BOOLEAN;
			VAR arg: A.Expr; p: C.ProcInfo; n: Str;
		BEGIN
			IF (call.args.len # 1) OR (RootIdent(call.callee) = NIL) THEN RETURN FALSE END;
			arg := call.args.Get(0)(A.Expr); IF ~(arg IS A.Ident) THEN RETURN FALSE END;
			n := arg(A.Ident).name; p := ProcOf(owner);
			IF VariableType(m, p, n) # NIL THEN RETURN FALSE END;
			RETURN (p # NIL) & p.types.Has(n^) OR m.types.Has(n^)
		END GuardCall;

		PROCEDURE VisitExpression (owner: Str; e: A.Expr);
			VAR calls: A.List; q: INTEGER; call: A.CallExpr; pt: T.Proc; name: Str; x2: ANYPTR; callee: C.ProcInfo;
				cf: A.Field;
		BEGIN
			IF (e = NIL) OR ~Ok() THEN RETURN END;
			calls := A.NewList(); IterExprCalls(e, calls);
			FOR q := 0 TO calls.len - 1 DO
				IF ~Ok() THEN RETURN END;
				call := calls.Get(q)(A.CallExpr);
				IF (call.callee IS A.Field) & (call.callee(A.Field).base IS A.Ident) & (call.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
					(* skip *)
				ELSE
					pt := IndirectType(owner, call.callee); IF ~Ok() THEN RETURN END;
					IF pt # NIL THEN
						IF pt.ret = NIL THEN T.FailS("a proper procedure cannot be called in an expression", call.line, call.col); RETURN END;
						NoteIndirect(owner, pt, call.args, call.line, call.col)
					ELSIF call.callee IS A.Ident THEN
						name := call.callee(A.Ident).name;
						IF C.IsBuiltinFunction(name^, m.procs) OR m.specFunctions.Has(name^)
							OR (VariableType(m, ProcOf(owner), name) # NIL) THEN
							(* builtin, specification function or type guard v(T) *)
						ELSE
							x2 := m.procs.Get(name^);
							IF x2 = NIL THEN
								callee := ResolveProcName(m, name, call.line, call.col); IF ~Ok() THEN RETURN END;
								T.FailB(C.Msg("undefined function ", name, ""), call.line, call.col); RETURN
							END;
							callee := x2(C.ProcInfo);
							IF callee.ret = NIL THEN
								T.FailB(C.Msg("procedure ", name, " has no return value and cannot be used in an expression"), call.line, call.col);
								RETURN
							END;
							NoteCall(owner, callee, call.args, call.line, call.col)
						END
					ELSIF C.cpDialect & GuardCall(owner, call) THEN
						(* CP: охрана типа d(T) при d — элемент массива, поле, внешняя переменная (разбор не отличает её от
							вызова); ObvVc.IsGuardCall/EvalTypeGuard (ADR 0012 п. 44) *)
					ELSIF C.cpDialect & ((call.callee IS A.Field) OR (call.callee IS A.Deref)) THEN
						NoteMethod(owner, call.args)	(* CP: метод без статической привязки, см. NoteMethod *)
					ELSE
						T.FailS("calls through procedure variables or fields are not supported", call.line, call.col); RETURN
					END
				END
			END
		END VisitExpression;

		PROCEDURE VisitProc (pn: Str; p: C.ProcInfo);
			VAR sts: A.List; q, r, lim: INTEGER; s: A.Stmt; name: Str; pt: T.Proc; callee: C.ProcInfo; tgt, inner: A.Expr;
				cf: A.Field;
		BEGIN
			sts := ObvScopes.AllStmts(p.body);
			FOR q := 0 TO sts.len - 1 DO
				IF ~Ok() THEN RETURN END;
				s := sts.Get(q)(A.Stmt);
				WITH s: A.Assign DO
					NoteWrite(pn, s.target); VisitExpression(pn, s.target); VisitExpression(pn, s.value)
				| s: A.CallStmt DO
					IF (s.callee IS A.Ident) & C.IsBuiltinProcedure(s.callee(A.Ident).name^, m.procs) THEN
						name := s.callee(A.Ident).name;
						IF s.args.len = 0 THEN T.Fail(C.Cat(name^, " expects arguments"), s.line, s.col); RETURN END;
						IF name^ = "UNPK" THEN lim := 2 ELSE lim := 1 END;
						IF lim > s.args.len THEN lim := s.args.len END;
						FOR r := 0 TO lim - 1 DO
							tgt := s.args.Get(r)(A.Expr);
							IF (RootIdent(tgt) = NIL) & ((name^ = "INC") OR (name^ = "DEC") OR (name^ = "INCL") OR (name^ = "EXCL"))
								& (SysVarArg(tgt, inner) = 2) THEN	(* INC(SYSTEM.VAL(T, d)): запись d, ObvVc.ExecSysUpdate *)
								NoteWrite(pn, inner); IF ~Ok() THEN RETURN END
							ELSE
								IF RootIdent(tgt) = NIL THEN
									T.Fail(C.Cat3("the first argument of ", name^, " must be a variable"), tgt.line, tgt.col); RETURN
								END;
								NoteWrite(pn, tgt); IF ~Ok() THEN RETURN END
							END
						END;
						IF name^ = "NEW" THEN NoteNew(pn, s.args.Get(0)(A.Expr)) END;
						FOR r := 0 TO s.args.len - 1 DO VisitExpression(pn, s.args.Get(r)(A.Expr)) END
					ELSIF (s.callee IS A.Ident) & m.invariantProcs.Has(s.callee(A.Ident).name^) THEN
						IF s.args.len # 1 THEN
							T.FailB(C.Msg("type invariant procedure ", s.callee(A.Ident).name, " takes exactly one argument"), s.line, s.col);
							RETURN
						END;
						VisitExpression(pn, s.args.Get(0)(A.Expr))
					ELSIF (s.callee IS A.Field) & (s.callee(A.Field).base IS A.Ident) & (s.callee(A.Field).base(A.Ident).name^ = "SYSTEM") THEN
						cf := s.callee(A.Field);
						IF (cf.name^ = "PUT") OR (cf.name^ = "MOVE") OR (cf.name^ = "COPY") THEN C.Incl(directMemory, pn) END;
						IF (cf.name^ = "GET") & (s.args.len >= 2) THEN NoteWrite(pn, s.args.Get(1)(A.Expr)) END;
						FOR r := 0 TO s.args.len - 1 DO VisitExpression(pn, s.args.Get(r)(A.Expr)) END
					ELSE
						pt := IndirectType(pn, s.callee); IF ~Ok() THEN RETURN END;
						IF pt # NIL THEN
							NoteIndirect(pn, pt, s.args, s.line, s.col);
							FOR r := 0 TO s.args.len - 1 DO VisitExpression(pn, s.args.Get(r)(A.Expr)) END
						ELSE
							IF s.callee IS A.Ident THEN callee := ResolveProcName(m, s.callee(A.Ident).name, s.line, s.col)
							ELSIF C.cpDialect & ((s.callee IS A.Field) OR (s.callee IS A.Deref)) THEN
								(* CP: метод, не привязанный статически (ObvCpLower), — процедура остаётся вне подмножества VC;
									рамка вызывающих — как у вызова неизвестной процедуры модуля *)
								callee := NIL; NoteMethod(pn, s.args)
							ELSIF s.callee IS A.Field THEN
								T.FailB(C.Msg("call of ", s.callee(A.Field).name, " through a field designator is not supported: Oberon-07 has no type-bound procedures, and procedure variables are not supported"),
									s.line, s.col);
								RETURN
							ELSE T.FailS("invalid procedure call", s.line, s.col); RETURN
							END;
							IF ~Ok() THEN RETURN END;
							IF callee # NIL THEN NoteCall(pn, callee, s.args, s.line, s.col) END;
							FOR r := 0 TO s.args.len - 1 DO VisitExpression(pn, s.args.Get(r)(A.Expr)) END
						END
					END
				| s: A.Assert DO VisitExpression(pn, s.cond)
				| s: A.If DO
					FOR r := 0 TO s.branches.len - 1 DO VisitExpression(pn, s.branches.Get(r)(A.IfBranch).cond) END
				| s: A.While DO VisitExpression(pn, s.cond)
				| s: A.Case DO VisitExpression(pn, s.expr)
				| s: A.For DO
					NoteWrite(pn, s.var); VisitExpression(pn, s.start); VisitExpression(pn, s.end);
					IF s.step # NIL THEN VisitExpression(pn, s.step) END
				| s: A.Repeat DO VisitExpression(pn, s.cond)
				| s: A.Return DO IF s.value # NIL THEN VisitExpression(pn, s.value) END
				ELSE
				END
			END
		END VisitProc;

		PROCEDURE Closure (seed: Map): Map;
			VAR res: Map; ch: BOOLEAN; q, r: INTEGER; es: A.Names;
		BEGIN
			res := C.NewSet(); C.InclKeys(res, seed);
			REPEAT
				ch := FALSE;
				FOR q := 0 TO nodes.len - 1 DO
					IF ~res.Has(nodes.Get(q)^) THEN
						es := C.Keys(SetAt(edges, nodes.Get(q)));
						FOR r := 0 TO es.len - 1 DO
							IF res.Has(es.Get(r)^) & ~res.Has(nodes.Get(q)^) THEN C.Incl(res, nodes.Get(q)); ch := TRUE END
						END
					END
				END
			UNTIL ~ch;
			RETURN res
		END Closure;

	BEGIN
		own := A.NewNames();
		FOR i := 0 TO m.procs.Slots() - 1 DO
			IF m.procs.At(i, key, v, x) & ~v(C.ProcInfo).isImported THEN own.Add(C.S(key^)) END
		END;
		direct := ObvMap.New(); edges := ObvMap.New(); varGlobal := ObvMap.New();
		FOR i := 0 TO own.len - 1 DO
			direct.Put(own.Get(i)^, C.NewSet()); edges.Put(own.Get(i)^, C.NewSet()); varGlobal.Put(own.Get(i)^, C.NewSet())
		END;
		nodes := A.NewNames(); FOR i := 0 TO own.len - 1 DO nodes.Add(own.Get(i)) END; nodes.Add(C.S(callback));
		direct.Put(callback, C.NewSet()); edges.Put(callback, C.NewSet()); varGlobal.Put(callback, C.NewSet());
		FOR i := 0 TO own.len - 1 DO
			IF ProcOf(own.Get(i)).parent = NIL THEN SetAt(edges, C.S(callback)).Put(own.Get(i)^, NIL) END
		END;
		directMemory := C.NewSet(); directHeap := C.NewSet(); directForeign := C.NewSet(); directAll := C.NewSet();
		importedNames := C.NewSet(); C.InclKeys(importedNames, m.importedVars);
		escaping := C.NewSet();
		NEW(esc); esc.m := m; esc.out := escaping;
		FOR i := 0 TO own.len - 1 DO
			esc.proc := ProcOf(own.Get(i)); ObvScopes.VisitStmtExprs(esc.proc.body, esc)
		END;
		esc.proc := NIL; ObvScopes.VisitStmtExprs(m.moduleBody.body, esc);
		sysImp := m.imports.Index("SYSTEM") >= 0;	(* память SYSTEM есть только у модуля с IMPORT SYSTEM *)
		NEW(adr); adr.m := m; adr.out := C.NewSet();
		IF C.cpDialect THEN
			FOR i := 0 TO own.len - 1 DO adr.proc := ProcOf(own.Get(i)); ObvScopes.VisitStmtExprs(adr.proc.body, adr) END;
			adr.proc := NIL; ObvScopes.VisitStmtExprs(m.moduleBody.body, adr)
		END;
		m.adrTaken := adr.out;
		FOR i := 0 TO escaping.Slots() - 1 DO
			IF escaping.At(i, key, v, x) THEN m.procs.Get(key^)(C.ProcInfo).escapes := TRUE END
		END;
		FOR i := 0 TO own.len - 1 DO
			VisitProc(own.Get(i), ProcOf(own.Get(i))); IF ~Ok() THEN RETURN END
		END;
		FOR i := 0 TO own.len - 1 DO
			cur := SetAt(edges, own.Get(i)); eset := C.NewSet();
			FOR j := 0 TO cur.Slots() - 1 DO
				IF cur.At(j, key, v, x) & (m.procs.Has(key^) OR (key^ = callback)) THEN eset.Put(key^, NIL) END
			END;
			edges.Put(own.Get(i)^, eset)
		END;
		(* процедуры, которые зовёт только тело модуля (formal-module.md, раздел 17): не экспортированы, не уходят
			значением, верхнего уровня, не метод (в имени нет "_"), ни одна процедура модуля их не зовёт *)
		FOR i := 0 TO own.len - 1 DO
			p := ProcOf(own.Get(i));
			p.bodyOnly := ~p.exported & ~p.escapes & (p.parent = NIL) & ~p.isModuleBody & ~p.dynSpec;
			FOR j := 0 TO ObvStr.Len(p.name^) - 1 DO IF p.name[j] = "_" THEN p.bodyOnly := FALSE END END;
			FOR j := 0 TO own.len - 1 DO
				IF p.bodyOnly & SetAt(edges, own.Get(j)).Has(own.Get(i)^) THEN p.bodyOnly := FALSE END
			END;
			IF p.bodyOnly & SetAt(edges, C.S(callback)).Delete(own.Get(i)^) THEN END	(* чужой код её не позовёт *)
		END;
		modified := ObvMap.New();
		FOR i := 0 TO nodes.len - 1 DO
			mset := C.NewSet(); C.InclKeys(mset, SetAt(direct, nodes.Get(i))); C.InclKeys(mset, SetAt(varGlobal, nodes.Get(i)));
			modified.Put(nodes.Get(i)^, mset)
		END;
		REPEAT
			changed := FALSE;
			FOR i := 0 TO nodes.len - 1 DO
				pname := nodes.Get(i); ks := C.Keys(SetAt(edges, pname));
				FOR j := 0 TO ks.len - 1 DO
					cur := SetAt(modified, ks.Get(j)); mset := SetAt(modified, pname);
					IF AddNew(mset, cur) THEN changed := TRUE END
				END
			END
		UNTIL ~changed;
		m.callbackGlobals := C.NewSet(); cur := SetAt(modified, C.S(callback));
		FOR j := 0 TO cur.Slots() - 1 DO
			IF cur.At(j, key, v, x) & ~C.IsFieldKey(key^) THEN m.callbackGlobals.Put(key^, NIL) END
		END;
		memW := Closure(directMemory); heapW := Closure(directHeap); allW := Closure(directAll);
		unk := C.NewSet();	(* процедуры с ребром к узлу callback и их вызывающие — рамка modifies такого не выражает *)
		FOR i := 0 TO own.len - 1 DO IF SetAt(edges, own.Get(i)).Has(callback) THEN C.Incl(unk, own.Get(i)) END END;
		unk := Closure(unk);
		C.InclKeys(directForeign, unk); foreign := Closure(directForeign);
		FOR i := 0 TO own.len - 1 DO
			p := ProcOf(own.Get(i)); p.foreignCalls := foreign.Has(own.Get(i)^);
			p.modified := C.NewSet(); p.heapFields := C.NewSet(); cur := SetAt(modified, own.Get(i));
			FOR j := 0 TO cur.Slots() - 1 DO
				IF cur.At(j, key, v, x) THEN
					IF C.IsFieldKey(key^) THEN p.heapFields.Put(key^, NIL) ELSE p.modified.Put(key^, NIL) END
				END
			END;
			p.writesMemory := memW.Has(own.Get(i)^); p.writesHeap := heapW.Has(own.Get(i)^);
			p.heapAll := allW.Has(own.Get(i)^);
			p.callsUnknown := unk.Has(own.Get(i)^)
		END
	END ComputeEffects;

	(* --- анализ модуля ------------------------------------------------- *)

	PROCEDURE CheckName (name: Str; line, col: INTEGER; seen: Map; IN kind: ARRAY OF CHAR);
		VAR b: Builder;
	BEGIN
		IF C.Reserved(name^) & ~(C.cpDialect & (name^ = "ADDRESS")) THEN	(* CP: ADDRESS — только SYSTEM.ADDRESS *)
			b := ObvStr.NewBuilder(); b.Add(kind); b.Char(" "); b.Repr(name^); b.Add(" shadows a predeclared identifier");
			T.FailB(b, line, col); RETURN
		END;
		IF seen.Has(name^) THEN T.FailB(C.Msg("duplicate declaration of ", name, " in this scope"), line, col); RETURN END;
		C.Incl(seen, name)
	END CheckName;

	PROCEDURE Real (m: A.Module; alias: Str): Str;
		VAR k: INTEGER;
	BEGIN
		k := m.importAliases.Index(alias^);
		IF k >= 0 THEN RETURN m.importReals.Get(k) END;
		RETURN alias
	END Real;

	PROCEDURE ParamType (params: A.List; name: Str): T.Type;
		VAR k: INTEGER;
	BEGIN
		FOR k := 0 TO params.len - 1 DO IF params.Get(k)(T.Param).name^ = name^ THEN RETURN params.Get(k)(T.Param).type END END;
		RETURN NIL
	END ParamType;

	PROCEDURE StubFrame (alias: Str; vars: Map; params: A.List; items: A.List): Map;
	(* modifies: заглушки -> рамка в именах клиента: переменная заглушки v -> alias.v (через указатель — и куча),
		обозначение через ^ / селектор чужой переменной / параметр -> "$heap", HEAP, MEMORY; голое имя закрытой
		переменной модуля — не видно клиенту, опускается *)
		VAR fr: Map; i, k: INTEGER; e, r: A.Expr; deref, sel, isPar: BOOLEAN; name: Str; x: ANYPTR;
	BEGIN
		IF items = NIL THEN RETURN NIL END;
		fr := C.NewSet();
		FOR i := 0 TO items.len - 1 DO
			e := items.Get(i)(A.Expr); r := e; deref := FALSE; sel := FALSE;
			LOOP
				IF r IS A.Field THEN sel := TRUE; r := r(A.Field).base
				ELSIF r IS A.Index THEN sel := TRUE; r := r(A.Index).base
				ELSIF r IS A.TypeGuard THEN r := r(A.TypeGuard).base
				ELSIF r IS A.Deref THEN deref := TRUE; r := r(A.Deref).base
				ELSE EXIT
				END
			END;
			IF r IS A.Ident THEN
				name := r(A.Ident).name; x := vars.Get(name^);
				isPar := FALSE; FOR k := 0 TO params.len - 1 DO IF params.Get(k)(T.Param).name^ = name^ THEN isPar := TRUE END END;
				IF ~sel & ~deref & (name^ = "HEAP") & (x = NIL) THEN fr.Put("$heap", NIL)
				ELSIF ~sel & ~deref & (name^ = "MEMORY") & (x = NIL) THEN fr.Put("$memory", NIL)
				ELSIF isPar THEN	(* VAR-параметр сам по себе — всегда в рамке; поле за указателем — рамка по полю *)
					IF (sel OR deref) & ~HeapLoc(NIL, NIL, e, ParamType(params, name), fr) THEN fr.Put("$heap", NIL) END
				ELSIF x # NIL THEN
					IF deref OR sel & (x(C.VarInfo).type IS T.Pointer) THEN
						IF ~HeapLoc(NIL, NIL, e, x(C.VarInfo).type, fr) THEN fr.Put("$heap", NIL) END
					ELSE fr.Put(C.Cat3(alias^, ".", name^)^, NIL)
					END
				ELSIF sel OR deref THEN fr.Put("$heap", NIL)
				END
			ELSE fr.Put("$heap", NIL)
			END
		END;
		RETURN fr
	END StubFrame;

	PROCEDURE OwnFrame (m: ModuleInfo; p: C.ProcInfo): Map;
	(* modifies: своей процедуры -> рамка: глобал (весь), импортная переменная M.x, обозначение в куче -> "$heap",
		HEAP, MEMORY; VAR-параметр — всегда в рамке (допускается и опускается); прочее — ошибка *)
		VAR fr: Map; i, k: INTEGER; e: A.Expr; root: A.Ident; name: Str; heap, byVar, isPar: BOOLEAN; b: Builder;
	BEGIN
		IF p.contract.modifies = NIL THEN RETURN NIL END;
		fr := C.NewSet();
		FOR i := 0 TO p.contract.modifies.len - 1 DO
			e := p.contract.modifies.Get(i)(A.Expr);
			IF (e IS A.Ident) & (e(A.Ident).name^ = "HEAP") & (VariableType(m, p, e(A.Ident).name) = NIL) THEN fr.Put("$heap", NIL)
			ELSIF (e IS A.Ident) & (e(A.Ident).name^ = "MEMORY") & (VariableType(m, p, e(A.Ident).name) = NIL) THEN fr.Put("$memory", NIL)
			ELSE
				root := RootIdent(e);
				IF root = NIL THEN T.FailB(C.Msg("modifies clause of ", p.name, ": not a variable designator"), e.line, e.col); RETURN fr END;
				name := root.name; isPar := FALSE; byVar := FALSE;
				FOR k := 0 TO p.params.len - 1 DO
					IF p.params.Get(k)(T.Param).name^ = name^ THEN isPar := TRUE; byVar := p.params.Get(k)(T.Param).byVar END
				END;
				heap := OnHeap(m, p, e); IF ~Ok() THEN RETURN fr END;
				IF heap THEN	(* поле записи за указателем — рамка по полю (TASK.md 16.6), иначе вся куча *)
					IF ~HeapLoc(m, p, e, VariableType(m, p, name), fr) THEN fr.Put("$heap", NIL) END
				ELSIF isPar & byVar THEN (* VAR-параметр: всегда в рамке *)
				ELSIF ~isPar & ~p.locals.Has(name^) & (m.globals.Has(name^) OR m.importedVars.Has(name^)) THEN fr.Put(name^, NIL)
				ELSE
					b := C.Msg("modifies clause of ", p.name, ": "); b.AddStr(name); b.Add(" is not a module variable");
					T.FailB(b, e.line, e.col); RETURN fr
				END
			END
		END;
		RETURN fr
	END OwnFrame;

	PROCEDURE ImportGhosts (stub: ObvStubs.StubModule);
	(* (*@ ghost field T.f *) заглушки: ключ поля кучи (запись T или цель указателя T, где объявлено f) в impGhosts *)
		VAR i, k: INTEGER; g, tn, fn: Str; x: ANYPTR; r, d: T.Record;
	BEGIN
		IF stub.initFields # NIL THEN
			FOR i := 0 TO stub.initFields.len - 1 DO	(* (*@ init field T.f: W.. *): поле f- пишет только инициализация (TASK.md 16.6) *)
				g := stub.initFields.Get(i); k := 0; WHILE (g[k] # 0X) & (g[k] # ".") DO INC(k) END;
				tn := ObvStr.Sub(g^, 0, k); fn := ObvStr.Sub(g^, k + 1, ObvStr.Len(g^) - k - 1);
				x := stub.types.Get(tn^); r := NIL;
				IF (x # NIL) & (x IS T.Pointer) THEN r := x(T.Pointer).target ELSIF (x # NIL) & (x IS T.Record) THEN r := x(T.Record) END;
				IF r # NIL THEN d := DeclRec(r, fn^); IF d # NIL THEN impInit.Put(FieldKey(d, fn^)^, T.Box(stub.initWriters.Get(i))) END END
			END
		END;
		IF stub.ghosts = NIL THEN RETURN END;
		FOR i := 0 TO stub.ghosts.len - 1 DO
			g := stub.ghosts.Get(i); k := 0; WHILE (g[k] # 0X) & (g[k] # ".") DO INC(k) END;
			IF g[k] = "." THEN
				tn := ObvStr.Sub(g^, 0, k); fn := ObvStr.Sub(g^, k + 1, ObvStr.Len(g^) - k - 1);
				x := stub.types.Get(tn^); r := NIL;
				IF (x # NIL) & (x IS T.Pointer) THEN r := x(T.Pointer).target ELSIF (x # NIL) & (x IS T.Record) THEN r := x(T.Record) END;
				IF r # NIL THEN d := DeclRec(r, fn^); IF d # NIL THEN impGhosts.Put(FieldKey(d, fn^)^, T.Box(fn)) END END
			END
		END
	END ImportGhosts;

	PROCEDURE CarryImportInvariant (alias, real: Str; stub: ObvStubs.StubModule; j: INTEGER; notes: A.List);
	(* (*@ exported invariant: P *) заглушки real (formal-module.md, раздел 18): имена переменных и констант модуля
		становятся M.x (как импортные имена клиента); P — в impInvs (клиент предполагает его при каждом чтении M.x),
		доверие — в impTrusted *)
		VAR t, why: Str; d: Builder; vars: A.Names; e: A.Expr; ii: ImportInvariant; ok: BOOLEAN;

		PROCEDURE Qual (e: A.Expr): BOOLEAN;
		BEGIN
			IF e = NIL THEN RETURN FALSE END;
			WITH e: A.Ident DO
				IF stub.vars.Has(e.name^) THEN e.name := C.Cat3(alias^, ".", e.name^); vars.Add(e.name); RETURN TRUE
				ELSIF stub.constants.Has(e.name^) THEN e.name := C.Cat3(alias^, ".", e.name^); RETURN TRUE
				END;
				RETURN FALSE
			| e: A.NilLit DO RETURN TRUE
			| e: A.BoolLit DO RETURN TRUE
			| e: A.IntLit DO RETURN TRUE
			| e: A.CharLit DO RETURN TRUE
			| e: A.BinOp DO RETURN Qual(e.left) & Qual(e.right)
			| e: A.UnOp DO RETURN Qual(e.operand)
			ELSE RETURN FALSE
			END
		END Qual;

	BEGIN
		t := stub.invariants.Get(j); vars := A.NewNames();
		e := ParseExpr(t, 0); ok := Ok(); IF ~ok THEN T.Reset() END;
		ok := ok & Qual(e) & (vars.len > 0);
		IF ~ok THEN
			d := ObvStr.NewBuilder(); d.Add("stub "); d.AddStr(real); d.Add(": exported invariant "); d.AddStr(t); d.Add(" not used (names)");
			notes.Add(T.Box(d.Done())); RETURN
		END;
		NEW(ii); ii.expr := e; ii.vars := vars; why := stub.invReasons.Get(j); ii.trusted := why^ # ""; impInvs.Add(ii);
		IF ii.trusted THEN
			d := ObvStr.NewBuilder(); d.AddStr(real); d.Add(" (imported): "); d.AddStr(t); d.Add(" -- "); d.AddStr(why);
			impTrusted.Add(d.Done())
		END
	END CarryImportInvariant;

	PROCEDURE StubVarsQualified (alias: Str; stub: ObvStubs.StubModule; sp: C.ProcInfo; c: A.Contract): A.Contract;
	(* контракт процедуры заглушки над её переменными (TASK.md 16: ObvStubGen переносит requires/ensures над x-): имена x ->
		alias.x, как импортные переменные клиента; копия (заглушка общая для клиентов) *)
		VAR names: A.Names; vals, l: A.List; j: INTEGER; key: ObvMap.Key; v: ANYPTR; x: LONGINT; nc: A.Contract; k: INTEGER;

		PROCEDURE Copy (src: A.List): A.List;
			VAR r: A.List; q: INTEGER;
		BEGIN
			r := A.NewList(); FOR q := 0 TO src.len - 1 DO r.Add(ObvFormal.SubstExpr(src.Get(q)(A.Expr), names, vals)) END; RETURN r
		END Copy;

	BEGIN
		IF (c = NIL) OR (stub.vars.Count() = 0) OR (c.requires.len + c.ensures.len = 0) THEN RETURN c END;
		names := A.NewNames(); vals := A.NewList();
		FOR j := 0 TO stub.vars.Slots() - 1 DO
			IF stub.vars.At(j, key, v, x) THEN
				l := NIL;
				FOR k := 0 TO sp.params.len - 1 DO IF sp.params.Get(k)(T.Param).name^ = key^ THEN l := A.NewList() END END;
				IF l = NIL THEN names.Add(C.S(key^)); vals.Add(A.NewIdent(C.Cat3(alias^, ".", key^), 0, 0)) END
			END
		END;
		IF names.len = 0 THEN RETURN c END;
		nc := C.NewContract(); nc^ := c^;
		nc.requires := Copy(c.requires); nc.ensures := Copy(c.ensures); nc.summaryEnsures := A.NewList();
		FOR j := 0 TO c.summaryEnsures.len - 1 DO	(* те же узлы, что в ensures (ObvVc сверяет по указателю) *)
			x := -1; FOR k := 0 TO c.ensures.len - 1 DO IF c.ensures.Get(k) = c.summaryEnsures.Get(j) THEN x := k END END;
			IF x >= 0 THEN nc.summaryEnsures.Add(nc.ensures.Get(SHORT(x)))
			ELSE nc.summaryEnsures.Add(ObvFormal.SubstExpr(c.summaryEnsures.Get(j)(A.Expr), names, vals))
			END
		END;
		RETURN nc
	END StubVarsQualified;

	PROCEDURE ImportStubs (m: A.Module; loader: ObvStubs.Loader; constants, types, importedVars, importedProcs,
		opaque: Map; notes: A.List);
		VAR i, j, k: INTEGER; alias, real, qn: Str; stub: ObvStubs.StubModule; key: ObvMap.Key; v: ANYPTR; x: LONGINT;
			vi: C.VarInfo; sp, pi: C.ProcInfo; layer, frameItems: A.List; blk: A.Annotation; extra, nc: A.Contract; b: Builder;
	BEGIN
		FOR i := 0 TO m.imports.len - 1 DO
			alias := m.imports.Get(i); real := Real(m, alias);
			IF real^ # "SYSTEM" THEN
				stub := loader.Load(real); IF ~Ok() THEN RETURN END;
				IF stub = NIL THEN C.Incl(opaque, alias)
				ELSE
					FOR j := 0 TO stub.constants.Slots() - 1 DO
						IF stub.constants.At(j, key, v, x) THEN constants.Put(C.Cat3(alias^, ".", key^)^, v) END
					END;
					FOR j := 0 TO stub.types.Slots() - 1 DO
						IF stub.types.At(j, key, v, x) THEN types.Put(C.Cat3(alias^, ".", key^)^, v) END
					END;
					FOR j := 0 TO stub.vars.Slots() - 1 DO
						IF stub.vars.At(j, key, v, x) THEN
							qn := C.Cat3(alias^, ".", key^); vi := v(C.VarInfo);
							importedVars.Put(qn^, C.NewVar(qn, vi.type, vi.line, vi.col, TRUE))
						END
					END;
					FOR j := 0 TO stub.procs.Slots() - 1 DO
						IF stub.procs.At(j, key, v, x) THEN
							qn := C.Cat3(alias^, ".", key^); sp := v(C.ProcInfo);
							layer := A.NewList();
							FOR k := 0 TO m.annotations.len - 1 DO
								blk := m.annotations.Get(k)(A.Annotation);
								IF (blk.target # NIL) & (blk.target^ = qn^) THEN layer.Add(blk) END
							END;
							nc := sp.contract;
							IF layer.len > 0 THEN
								extra := C.BuildContract(qn, layer, sp.params, C.NewSet(), sp.consts, C.NewSet(), sp.ret # NIL,
									C.NewSet(), FALSE, NIL, NIL);
								IF ~Ok() THEN RETURN END;
								nc := C.NewContract();
								nc.requires.AddAll(sp.contract.requires); nc.requires.AddAll(extra.requires);
								nc.ensures.AddAll(sp.contract.ensures); nc.ensures.AddAll(extra.ensures);
								nc.noCallback := sp.contract.noCallback OR extra.noCallback
							END;
							nc := StubVarsQualified(alias, stub, sp, nc);
							pi := C.NewProcInfo(qn, sp.line, sp.col);
							pi.params := sp.params; pi.ret := sp.ret; pi.consts := sp.consts; pi.types := sp.types;
							pi.contract := nc; pi.isImported := TRUE; pi.sourceName := qn; pi.noCallback := nc.noCallback;
							IF pi.noCallback & ~(stub.generated & sp.contract.noCallback) THEN	(* рукописная пометка — доверие (раздел 17) *)
								b := ObvStr.NewBuilder(); b.AddStr(qn); b.Add(" (imported): nocallback -- hand-written stub, not verified");
								impTrusted.Add(b.Done())
							END;
							frameItems := sp.contract.modifies;
							IF (layer.len > 0) & (extra.modifies # NIL) THEN
								IF frameItems = NIL THEN frameItems := A.NewList() ELSE frameItems := frameItems.Copy() END;
								frameItems.AddAll(extra.modifies)
							END;
							pi.frame := StubFrame(alias, stub.vars, sp.params, frameItems);
							importedProcs.Put(qn^, pi);
							IF stub.methods.Has(key^) THEN impMethods.Put(qn^, stub.methods.Get(key^)) END
						END
					END;
					ImportGhosts(stub);
					FOR j := 0 TO stub.invariants.len - 1 DO CarryImportInvariant(alias, real, stub, j, notes) END;
					IF ~Ok() THEN RETURN END;
					FOR j := 0 TO stub.dropped.Slots() - 1 DO
						IF stub.dropped.At(j, key, v, x) THEN
							b := ObvStr.NewBuilder(); b.Add("stub "); b.AddStr(real); b.Add(": "); b.Add(key^); b.Add(" dropped (");
							b.AddStr(v(T.Name).s); b.Char(")"); notes.Add(T.Box(b.Done()))
						END
					END
				END
			END
		END
	END ImportStubs;

	PROCEDURE FirstPass (pd: A.ProcDecl; parent: Str; constants, types: Map; procs: Map): C.ProcInfo;
		VAR baseConsts, baseTypes, outer, paramNames, localNames, localConsts, merged, localTypes, localVars, paramMap: Map;
			cvScope: A.List;
			pinfo, p: C.ProcInfo; i, j: INTEGER; prm: A.Param; tp: T.Param; pt, rt, vt: T.Type; cd: A.ConstDecl;
			td: A.TypeDecl; vd: A.VarDecl; cv: C.ConstValue; params: A.List; b: Builder; key: ObvMap.Key; v: ANYPTR;
			x: LONGINT;
	BEGIN
		IF parent = NIL THEN baseConsts := constants; baseTypes := types; outer := ObvMap.New()
		ELSE
			pinfo := procs.Get(parent^)(C.ProcInfo);
			baseConsts := pinfo.consts; baseTypes := pinfo.types;
			outer := ObvScopes.CopyMap(pinfo.outer);
			FOR i := 0 TO pinfo.params.len - 1 DO
				tp := pinfo.params.Get(i)(T.Param); outer.Put(tp.name^, C.NewVar(tp.name, tp.type, tp.line, tp.col, FALSE))
			END;
			FOR i := 0 TO pinfo.locals.Slots() - 1 DO
				IF pinfo.locals.At(i, key, v, x) THEN outer.Put(key^, v) END
			END
		END;
		params := A.NewList(); paramNames := C.NewSet();
		FOR i := 0 TO pd.params.len - 1 DO
			prm := pd.params.Get(i)(A.Param);
			IF paramNames.Has(prm.name^) THEN T.FailB(C.Msg("duplicate formal parameter ", prm.name, ""), prm.line, prm.col); RETURN NIL END;
			C.Incl(paramNames, prm.name);
			b := ObvStr.NewBuilder(); b.AddStr(pd.name); b.Char("."); b.AddStr(prm.name);
			pt := C.ResolveTypeExpr(prm.type, baseTypes, baseConsts, TRUE, b.Done(), NIL); IF ~Ok() THEN RETURN NIL END;
			IF ~((pt IS T.Prim) OR (pt IS T.Array) OR (pt IS T.Record) OR (pt IS T.Pointer) OR (pt IS T.Proc)) THEN
				T.FailS("unsupported parameter type", prm.line, prm.col); RETURN NIL
			END;
			params.Add(T.NewParam(prm.name, pt, prm.byVar, prm.line, prm.col));
			params.Get(params.len - 1)(T.Param).inMode := prm.inMode
		END;
		rt := NIL;
		IF pd.returnType # NIL THEN
			rt := C.ResolveTypeExpr(pd.returnType, baseTypes, baseConsts, FALSE, C.Cat(pd.name^, ".result"), NIL);
			IF ~Ok() THEN RETURN NIL END
		END;
		localNames := C.NewSet(); C.InclKeys(localNames, paramNames);
		localConsts := ObvMap.New();
		(* LEN(x) в константах и длинах массивов (ADR 0012 п. 45): локальные, параметры, объемлющие, глобальные, импортные *)
		localVars := ObvMap.New(); cvScope := A.NewList(); cvScope.Add(localVars);
		paramMap := ObvMap.New(); FOR i := 0 TO params.len - 1 DO paramMap.Put(params.Get(i)(T.Param).name^, params.Get(i)) END;
		cvScope.Add(paramMap); cvScope.Add(outer); IF cvModule # NIL THEN cvScope.AddAll(cvModule) END;
		FOR i := 0 TO pd.consts.len - 1 DO
			cd := pd.consts.Get(i)(A.ConstDecl);
			IF localNames.Has(cd.name^) OR C.Reserved(cd.name^) THEN
				T.FailB(C.Msg("duplicate or shadowing local constant ", cd.name, ""), cd.line, cd.col); RETURN NIL
			END;
			C.Incl(localNames, cd.name);
			merged := ObvScopes.CopyMap(baseConsts);
			FOR j := 0 TO localConsts.Slots() - 1 DO
				IF localConsts.At(j, key, v, x) THEN merged.Put(key^, v) END
			END;
			C.constTypes := baseTypes; C.constVars := cvScope;
			cv := C.ConstEval(cd.expr, merged); C.constTypes := NIL; C.constVars := NIL; IF ~Ok() THEN RETURN NIL END;
			localConsts.Put(cd.name^, cv)
		END;
		(* без своих констант и типов — общие карты объемлющей области (копия на каждую процедуру — n²: CtlExcel9) *)
		IF pd.consts.len = 0 THEN merged := baseConsts
		ELSE
			merged := ObvScopes.CopyMap(baseConsts);
			FOR i := 0 TO localConsts.Slots() - 1 DO IF localConsts.At(i, key, v, x) THEN merged.Put(key^, v) END END
		END;
		IF pd.types.len = 0 THEN localTypes := baseTypes ELSE localTypes := ObvScopes.CopyMap(baseTypes) END;
		FOR i := 0 TO pd.types.len - 1 DO
			td := pd.types.Get(i)(A.TypeDecl);
			IF localNames.Has(td.name^) OR C.Reserved(td.name^) THEN
				T.FailB(C.Msg("duplicate or shadowing local type ", td.name, ""), td.line, td.col); RETURN NIL
			END;
			C.Incl(localNames, td.name)
		END;
		C.ResolveTypeSection(pd.types, localTypes, merged, C.Cat(pd.name^, ".")^, NIL); IF ~Ok() THEN RETURN NIL END;
		FOR i := 0 TO pd.vars.len - 1 DO
			vd := pd.vars.Get(i)(A.VarDecl);
			IF localNames.Has(vd.name^) OR C.Reserved(vd.name^) THEN
				T.FailB(C.Msg("duplicate or shadowing local variable ", vd.name, ""), vd.line, vd.col); RETURN NIL
			END;
			C.Incl(localNames, vd.name);
			C.constVars := cvScope;
			vt := C.ResolveTypeExpr(vd.type, localTypes, merged, FALSE, C.Cat3(pd.name^, ".", vd.name^), NIL);
			C.constVars := NIL;
			IF ~Ok() THEN RETURN NIL END;
			localVars.Put(vd.name^, C.NewVar(vd.name, vt, vd.line, vd.col, FALSE))
		END;
		p := C.NewProcInfo(pd.name, pd.line, pd.col);
		p.params := params; p.ret := rt; p.consts := merged; p.types := localTypes; p.locals := localVars; p.body := pd.body;
		p.parent := parent; p.outer := outer;
		IF pd.sourceName # NIL THEN p.sourceName := pd.sourceName ELSE p.sourceName := pd.name END;
		p.exported := pd.exported & (parent = NIL);
		IF pd.isCode THEN p.isImported := TRUE END;	(* CP [code]: тела нет — вызов как у импортной без контракта (хавок) *)
		IF pd.dynSpec THEN p.isImported := TRUE; p.dynSpec := TRUE END;	(* CP: T_M_Contract — контракт без тела *)
		IF pd.dynSpec & ~pd.havocSpec THEN p.ownSpec := TRUE END;
		p.refines := pd.refines; p.frameSpecs := pd.frameSpecs;
		RETURN p
	END FirstPass;

	PROCEDURE InvDesType (rec: T.Record; e: A.Expr; param: Str): T.Type;
	(* тип обозначения от параметра инварианта (NIL — не обозначение от параметра или неизвестно) *)
		VAR t: T.Type; f: T.Field;
	BEGIN
		IF (e IS A.Ident) & (e(A.Ident).name^ = param^) THEN RETURN rec
		ELSIF e IS A.Field THEN
			t := InvDesType(rec, e(A.Field).base, param);
			IF (t # NIL) & (t IS T.Record) THEN
				f := t(T.Record).FieldOf(e(A.Field).name^); IF ~T.Ok() THEN T.SetErr(NIL); RETURN NIL END;
				IF f # NIL THEN RETURN f.type END
			END
		ELSIF e IS A.Index THEN
			t := InvDesType(rec, e(A.Index).base, param);
			IF (t # NIL) & (t IS T.Array) THEN RETURN t(T.Array).elem END
		END;
		RETURN NIL
	END InvDesType;

	PROCEDURE IsPtr (t: T.Type): BOOLEAN;
	BEGIN
		RETURN (t # NIL) & (t IS T.Pointer)
	END IsPtr;

	PROCEDURE InvForeign (rec: T.Record; e: A.Expr; globals: Map; param: Str; bound: Map): A.Expr;
	(* первое чтение чужого в инварианте записи: переменная модуля (не параметр, не связанная квантором) или p^ *)
		VAR i: INTEGER; r: A.Expr; inner: Map; se: A.SetElem;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Ident DO
			IF (e.name^ # param^) & ~bound.Has(e.name^) & globals.Has(e.name^) THEN RETURN e END
		| e: A.Deref DO RETURN e
		| e: A.Field DO
			IF IsPtr(InvDesType(rec, e.base, param)) THEN RETURN e END;
			RETURN InvForeign(rec, e.base, globals, param, bound)
		| e: A.Index DO
			IF IsPtr(InvDesType(rec, e.base, param)) THEN RETURN e END;
			r := InvForeign(rec, e.base, globals, param, bound); IF r = NIL THEN r := InvForeign(rec, e.index, globals, param, bound) END;
			RETURN r
		| e: A.TypeGuard DO RETURN InvForeign(rec, e.base, globals, param, bound)
		| e: A.BinOp DO
			r := InvForeign(rec, e.left, globals, param, bound); IF r = NIL THEN r := InvForeign(rec, e.right, globals, param, bound) END;
			RETURN r
		| e: A.UnOp DO RETURN InvForeign(rec, e.operand, globals, param, bound)
		| e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO
				r := InvForeign(rec, e.args.Get(i)(A.Expr), globals, param, bound); IF r # NIL THEN RETURN r END
			END
		| e: A.QuantExpr DO
			inner := ObvScopes.CopyMap(bound);
			FOR i := 0 TO e.vars.len - 1 DO C.Incl(inner, e.vars.Get(i)) END;
			r := InvForeign(rec, e.domain, globals, param, inner); IF r = NIL THEN r := InvForeign(rec, e.body, globals, param, inner) END;
			RETURN r
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem);
				r := InvForeign(rec, se.first, globals, param, bound); IF r = NIL THEN r := InvForeign(rec, se.last, globals, param, bound) END;
				IF r # NIL THEN RETURN r END
			END
		ELSE
		END;
		RETURN NIL
	END InvForeign;

	PROCEDURE TypeInvariants (m: A.Module; types, constants, globals, procs, spec: Map; system: BOOLEAN;
		invs: A.List; invProcs: Map);
		VAR i, j, k: INTEGER; td: A.TypeDecl; x: ANYPTR; pt: T.Proc; link, cl: C.RawClause; blk: A.Annotation;
			cls: A.List; rec: T.Record; pname: Str; proc: C.ProcInfo; pd: A.ProcDecl; b: Builder; ok: BOOLEAN;
			preds: A.List; err: ObvErrors.Error; allowed: Map; inv: InvariantInfo; param: T.Param; c: Str; e: A.Expr;
	BEGIN
		FOR i := 0 TO m.types.len - 1 DO
			td := m.types.Get(i)(A.TypeDecl); x := types.Get(td.name^);
			IF (x # NIL) & (x IS T.Proc) THEN
				pt := x(T.Proc); pt.consts := constants;
				IF (td.annotations.len > 0) & (pt.name^ = td.name^) THEN
					pt.contract := C.BuildContract(td.name, td.annotations, pt.params, C.NewSet(), constants, C.NewSet(),
						pt.ret # NIL, TypeNames(types), system, spec, NIL);
					IF ~Ok() THEN RETURN END
				ELSIF td.annotations.len > 0 THEN
					T.Fail(C.Cat("a contract annotation must be on the declaration of the procedure type itself, not on ", td.name^),
						td.line, td.col);
					RETURN
				END
			ELSE
				link := NIL;
				FOR j := 0 TO td.annotations.len - 1 DO
					blk := td.annotations.Get(j)(A.Annotation);
					cls := C.SplitAnnotation(blk); IF ~Ok() THEN RETURN END;
					FOR k := 0 TO cls.len - 1 DO
						cl := cls.Get(k)(C.RawClause);
						IF cl.keyword^ # "invariant" THEN
							b := C.Msg("unsupported annotation clause ", cl.keyword, " on type "); b.AddStr(td.name);
							b.Add("; only 'invariant: ProcName' is allowed here"); T.FailB(b, cl.line, blk.col); RETURN
						END;
						IF link # NIL THEN
							b := ObvStr.NewBuilder(); b.Add("type "); b.AddStr(td.name); b.Add(" has more than one invariant annotation");
							T.FailB(b, cl.line, blk.col); RETURN
						END;
						link := cl
					END
				END;
				IF link # NIL THEN
					IF (x = NIL) OR ~(x IS T.Record) THEN
						b := ObvStr.NewBuilder(); b.Add("invariant annotation on "); b.AddStr(td.name);
						b.Add(": only record types can have a type invariant"); T.FailB(b, td.line, td.col); RETURN
					END;
					rec := x(T.Record);
					c := link.text; pname := ObvStr.New(c^);	(* уже без краевых пробелов *)
					ok := (pname[0] # 0X) & IsLetter(pname[0]);
					j := 1; WHILE ok & (pname[j] # 0X) DO ok := IsLetter(pname[j]) OR (pname[j] >= "0") & (pname[j] <= "9"); INC(j) END;
					IF ~ok THEN
						b := ObvStr.NewBuilder(); b.Add("invariant annotation on "); b.AddStr(td.name);
						b.Add(" must name a procedure: '(*@ invariant: ProcName *)'"); T.FailB(b, link.line, td.col); RETURN
					END;
					x := procs.Get(pname^);
					IF x = NIL THEN
						b := C.Msg("invariant procedure ", pname, " of type "); b.AddStr(td.name); b.Add(" is not declared");
						T.FailB(b, link.line, td.col); RETURN
					END;
					proc := x(C.ProcInfo);
					pd := NIL; FOR j := 0 TO m.procs.len - 1 DO IF m.procs.Get(j)(A.ProcDecl).name^ = pname^ THEN pd := m.procs.Get(j)(A.ProcDecl) END END;
					IF (proc.params.len # 1) OR ~proc.params.Get(0)(T.Param).byVar OR (proc.params.Get(0)(T.Param).type # rec)
						OR (proc.ret # NIL) THEN
						b := C.Msg("invariant procedure ", pname, " must have the signature PROCEDURE "); b.AddStr(pname);
						b.Add("(VAR x: "); b.AddStr(td.name); b.Add(") (exactly one VAR parameter of the type, no result)");
						T.FailB(b, proc.line, proc.col); RETURN
					END;
					x := invProcs.Get(pname^);
					IF x # NIL THEN
						b := C.Msg("procedure ", pname, " is already the invariant of "); b.AddStr(x(InvariantInfo).record.name);
						T.FailB(b, link.line, td.col); RETURN
					END;
					IF (pd.consts.len > 0) OR (pd.types.len > 0) OR (pd.vars.len > 0) THEN
						T.FailB(C.Msg("invariant procedure ", pname, " must not have local declarations"), proc.line, proc.col); RETURN
					END;
					IF pd.annotations.len > 0 THEN
						T.FailB(C.Msg("annotations are not supported on invariant procedure ", pname, "; write ASSERT statements in its body"),
							proc.line, proc.col);
						RETURN
					END;
					ok := proc.body.len > 0;
					FOR j := 0 TO proc.body.len - 1 DO IF ~(proc.body.Get(j) IS A.Assert) THEN ok := FALSE END END;
					IF ~ok THEN
						b := C.Msg("invariant procedure ", pname, " of "); b.AddStr(td.name);
						b.Add(" must consist of top-level ASSERT statements only"); T.FailB(b, proc.line, proc.col); RETURN
					END;
					param := proc.params.Get(0)(T.Param);
					ObvRoles.TypeInvariantPredicates(proc.body, pname, preds, err);
					IF err # NIL THEN T.SetErr(err); RETURN END;
					(* 13.5, допустимость (pack/unpack): инвариант читает только свою запись — ни переменных модуля,
						ни объектов в куче через p^ (неявное p.f ловит ObvVc при вычислении) *)
					FOR j := 0 TO preds.len - 1 DO
						e := InvForeign(rec, preds.Get(j)(A.Expr), globals, param.name, C.NewSet());
						IF e # NIL THEN
							b := C.Msg("invariant of ", rec.name, " (procedure "); b.AddStr(pname);
							IF e IS A.Ident THEN b.Add(") reads module variable "); b.AddStr(e(A.Ident).name)
							ELSE b.Add(") dereferences a pointer")
							END;
							b.Add(": a record invariant may read only its own record and constants (pack/unpack methodology, ");
							b.Add("formal-module.md section 13)");
							T.FailB(b, e.line, e.col); RETURN
						END
					END;
					allowed := C.NewSet(); C.Incl(allowed, param.name); C.InclKeys(allowed, constants);
					FOR j := 0 TO preds.len - 1 DO
						C.CheckContractExpr(preds.Get(j)(A.Expr), allowed, C.NewSet(), FALSE, FALSE, C.Cat("invariant of ", rec.name^),
							NIL, FALSE, spec);
						IF ~Ok() THEN RETURN END
					END;
					NEW(inv); inv.record := rec; inv.procName := pname; inv.proc := proc; inv.paramName := param.name;
					inv.predicates := preds; inv.line := proc.line; inv.col := proc.col;
					invs.Add(inv); invProcs.Put(pname^, inv)
				END
			END
		END
	END TypeInvariants;

	(* --- packed object invariant (TASK.md 16): допустимость и поля чтения ---------------------------------- *)

	PROCEDURE IsPackedCall (e: A.Expr): BOOLEAN;
	BEGIN
		RETURN (e # NIL) & (e IS A.CallExpr) & (e(A.CallExpr).callee IS A.Ident) & (e(A.CallExpr).callee(A.Ident).name^ = "PACKED")
	END IsPackedCall;

	PROCEDURE PackedFail (IN tname, msg: ARRAY OF CHAR; line, col: INTEGER);
		VAR b: Builder;
	BEGIN
		b := ObvStr.NewBuilder(); b.Add("packed object invariant of "); b.Add(tname); b.Add(": "); b.Add(msg); T.FailB(b, line, col)
	END PackedFail;

	PROCEDURE PackedWalk (e: A.Expr; pos, logical: BOOLEAN; r: T.Record; IN tname: ARRAY OF CHAR; spec, reads: Map);
	(* pos — полярность (PACKED только положительно: флаг монотонен, Pack не ломает чужие инварианты);
		logical — позиция логической связки (вне её PACKED запрещён: сравнение, аргумент и т. п.);
		поля — только объекта self (неявное разыменование — только у self) *)
		VAR i: INTEGER; root: A.Expr; chain: A.List; t: T.Type; f: T.Field; first: Str;
	BEGIN
		IF ~Ok() OR (e = NIL) THEN RETURN END;
		IF IsPackedCall(e) THEN
			IF ~logical OR ~pos THEN PackedFail(tname, "PACKED (Formal.Packed) is allowed only positively (not under ~, on the left of ->, in comparisons)", e.line, e.col); RETURN END;
			IF e(A.CallExpr).args.len # 1 THEN PackedFail(tname, "PACKED expects one pointer", e.line, e.col); RETURN END;
			PackedWalk(e(A.CallExpr).args.Get(0)(A.Expr), TRUE, FALSE, r, tname, spec, reads); RETURN
		END;
		WITH e: A.BinOp DO
			IF (e.op^ = "&") OR (e.op^ = "OR") THEN
				PackedWalk(e.left, pos, logical, r, tname, spec, reads); PackedWalk(e.right, pos, logical, r, tname, spec, reads)
			ELSIF e.op^ = "->" THEN
				PackedWalk(e.left, ~pos, logical, r, tname, spec, reads); PackedWalk(e.right, pos, logical, r, tname, spec, reads)
			ELSE PackedWalk(e.left, pos, FALSE, r, tname, spec, reads); PackedWalk(e.right, pos, FALSE, r, tname, spec, reads)
			END
		| e: A.UnOp DO
			IF e.op^ = "~" THEN PackedWalk(e.operand, ~pos, logical, r, tname, spec, reads)
			ELSE PackedWalk(e.operand, pos, FALSE, r, tname, spec, reads)
			END
		| e: A.QuantExpr DO
			PackedWalk(e.domain, ~pos, logical, r, tname, spec, reads); PackedWalk(e.body, pos, logical, r, tname, spec, reads)
		| e: A.CallExpr DO
			IF (e.callee IS A.Ident) & ((spec # NIL) & spec.Has(e.callee(A.Ident).name^)
				OR (e.callee(A.Ident).name^ = "Reach") OR (e.callee(A.Ident).name^ = "ListLen")) THEN
				PackedFail(tname, "calls of specification functions and Reach/ListLen are not allowed (they may read other objects)", e.line, e.col); RETURN
			END;
			IF ~(e.callee IS A.Ident) & ~((e.callee IS A.Field) & (e.callee(A.Field).base IS A.Ident)) THEN
				PackedWalk(e.callee, pos, FALSE, r, tname, spec, reads)
			END;
			FOR i := 0 TO e.args.len - 1 DO PackedWalk(e.args.Get(i)(A.Expr), pos, FALSE, r, tname, spec, reads) END
		| e: A.Field DO
			(* цепочка полей/индексов до корня: корень — self (или self^), промежуточных указателей нет *)
			chain := A.NewList(); root := e;
			WHILE (root IS A.Field) OR (root IS A.Index) DO
				chain.Add(root);
				IF root IS A.Field THEN root := root(A.Field).base ELSE PackedWalk(root(A.Index).index, pos, FALSE, r, tname, spec, reads); root := root(A.Index).base END
			END;
			IF root IS A.Deref THEN root := root(A.Deref).base END;
			IF ~((root IS A.Ident) & (root(A.Ident).name^ = "self")) THEN
				PackedFail(tname, "the invariant may read only fields of self (other objects may be unpacked and changed)", e.line, e.col); RETURN
			END;
			t := r; first := NIL;
			FOR i := chain.len - 1 TO 0 BY -1 DO
				IF chain.Get(i) IS A.Field THEN
					IF ~(t IS T.Record) THEN PackedFail(tname, "the invariant may read only fields of self (no dereference of its fields)", e.line, e.col); RETURN END;
					f := t(T.Record).FieldOf(chain.Get(i)(A.Field).name^);
					IF ~T.Ok() OR (f = NIL) THEN T.SetErr(NIL); PackedFail(tname, "unknown field", e.line, e.col); RETURN END;
					IF first = NIL THEN first := f.name END;
					t := f.type
				ELSE
					IF ~(t IS T.Array) THEN PackedFail(tname, "the invariant may read only fields of self (no dereference of its fields)", e.line, e.col); RETURN END;
					t := t(T.Array).elem
				END
			END;
			IF first # NIL THEN reads.Put(first^, NIL) END
		| e: A.Index DO PackedWalk(e.base, pos, FALSE, r, tname, spec, reads); PackedWalk(e.index, pos, FALSE, r, tname, spec, reads)
		| e: A.Deref DO
			IF ~((e.base IS A.Ident) & (e.base(A.Ident).name^ = "self")) THEN
				PackedFail(tname, "the invariant may read only fields of self", e.line, e.col)
			END
		| e: A.TypeGuard DO PackedWalk(e.base, pos, FALSE, r, tname, spec, reads)
		| e: A.OldExpr DO PackedFail(tname, "old is not allowed", e.line, e.col)
		ELSE
		END
	END PackedWalk;

	PROCEDURE PackedAdmissible (e: A.Expr; pt: T.Pointer; tname: Str; spec: Map): Map;
		VAR reads: Map;
	BEGIN
		reads := ObvMap.New();
		PackedWalk(e, TRUE, TRUE, pt.target, tname^, spec, reads);
		RETURN reads
	END PackedAdmissible;

	PROCEDURE ObjInvMatch (IN s: ARRAY OF CHAR; OUT tname: Str; OUT start: INTEGER; OUT packed: BOOLEAN): BOOLEAN;
	(* _OBJINV_RE: [packed] object invariant Name: хвост, без учёта регистра *)
		VAR i, j: INTEGER;
	BEGIN
		i := 0; Ws(s, i); packed := FALSE;
		j := i; IF Lit(s, j, "packed", TRUE) & Ws1(s, j) THEN packed := TRUE; i := j END;
		IF ~(Lit(s, i, "object", TRUE) & Ws1(s, i) & Lit(s, i, "invariant", TRUE) & Ws1(s, i)) THEN RETURN FALSE END;
		IF ~Name(s, i, tname) THEN RETURN FALSE END;
		Ws(s, i); IF s[i] # ":" THEN RETURN FALSE END;
		start := i + 1;
		RETURN TRUE
	END ObjInvMatch;

	PROCEDURE ModuleAnnotations (m: A.Module; types, constants, globals, spec: Map; system: BOOLEAN; info: ModuleInfo);
		VAR i, j, k, line, n: INTEGER; blk: A.Annotation; tname, text: Str; c: Str; x, y: ANYPTR; pt: T.Pointer;
			e: A.Expr; allowed: Map; alloc, packed: BOOLEAN; td: A.TypeDecl; oi: ObjectInvariant; cls: A.List; cl: C.RawClause;
			b: Builder; lastTrusted: Str; reads: Map;
	BEGIN
		lastTrusted := NIL;
		FOR i := 0 TO m.annotations.len - 1 DO
			blk := m.annotations.Get(i)(A.Annotation); c := blk.content;
			IF ObjInvMatch(c^, tname, k, packed) THEN
				n := ObvStr.Len(c^);
				line := blk.line; FOR j := 0 TO k - 1 DO IF c[j] = 0AX THEN INC(line) END END;
				x := types.Get(tname^);
				IF (x = NIL) OR ~(x IS T.Pointer) OR (x(T.Pointer).target = NIL) THEN
					T.FailB(C.Msg("object invariant: ", tname, " is not a pointer-to-record type of this module"), line, blk.col);
					RETURN
				END;
				pt := x(T.Pointer);
				WHILE (k < n) & ObvStr.IsSpace(c[k]) DO INC(k) END;
				WHILE (n > k) & ObvStr.IsSpace(c[n - 1]) DO DEC(n) END;
				text := ObvStr.Sub(c^, k, n - k);
				IF text^ = "" THEN T.FailS("empty object invariant", line, blk.col); RETURN END;
				e := ParseExpr(text, line); IF ~Ok() THEN RETURN END;
				allowed := C.NewSet(); C.InclKeys(allowed, globals); C.InclKeys(allowed, constants); C.Incl(allowed, C.S("self"));
				C.CheckContractExpr(e, allowed, C.NewSet(), FALSE, FALSE, C.Cat("object invariant of ", tname^), TypeNames(types),
					system, spec);
				IF ~Ok() THEN RETURN END;
				reads := NIL;
				IF packed THEN reads := PackedAdmissible(e, pt, tname, spec); IF ~Ok() THEN RETURN END END;
				alloc := FALSE;
				FOR j := 0 TO m.types.len - 1 DO
					td := m.types.Get(j)(A.TypeDecl);
					IF td.exported THEN
						y := types.Get(td.name^);
						IF (y # NIL) & ((y = pt.target) OR (y IS T.Pointer) & (y(T.Pointer).target = pt.target)) THEN alloc := TRUE END
					END
				END;
				NEW(oi); oi.typeName := tname; oi.ptype := pt; oi.expr := e; oi.line := line; oi.col := blk.col;
				oi.clientAllocatable := alloc; oi.packed := packed; oi.reads := reads; info.objectInvariants.Add(oi)
			ELSE
				cls := C.SplitAnnotation(blk); IF ~Ok() THEN RETURN END;
				FOR j := 0 TO cls.len - 1 DO
					cl := cls.Get(j)(C.RawClause);
					IF cl.keyword^ = "exported invariant" THEN info.exportedInvariant := TRUE;	(* тот же global invariant, виден клиентам *)
						e := ParseExpr(cl.text, cl.line); IF ~Ok() THEN RETURN END;
						info.exportedInvs.Add(e)
					ELSIF cl.keyword^ = "trusted reason" THEN
						b := ObvStr.NewBuilder(); b.AddStr(info.name); b.Add(": ");
						IF lastTrusted # NIL THEN b.AddStr(lastTrusted) END;
						b.Add(" -- "); b.AddStr(cl.text); info.trusted.Add(b.Done())
					ELSIF (cl.keyword^ # "module invariant") & (cl.keyword^ # "global invariant") & (cl.keyword^ # "trusted global invariant") THEN
						T.FailB(C.Msg("unsupported clause ", cl.keyword, " in a module annotation; only 'module invariant: P' and 'global invariant: P' are allowed here"),
							cl.line, blk.col);
						RETURN
					ELSE
					IF cl.text^ = "" THEN T.FailS("empty module invariant", cl.line, blk.col); RETURN END;
					e := ParseExpr(cl.text, cl.line); IF ~Ok() THEN RETURN END;
					allowed := C.NewSet(); C.InclKeys(allowed, globals); C.InclKeys(allowed, constants);
					C.CheckContractExpr(e, allowed, C.NewSet(), FALSE, FALSE, C.S("module invariant"), TypeNames(types), system, spec);
					IF ~Ok() THEN RETURN END;
					IF cl.keyword^ = "trusted global invariant" THEN info.globalInvariants.Add(e); info.trustedInvariants.Add(e); lastTrusted := cl.text
					ELSIF cl.keyword^ = "global invariant" THEN info.globalInvariants.Add(e) ELSE info.moduleInvariants.Add(e) END
					END
				END
			END
		END
	END ModuleAnnotations;


	PROCEDURE MentionsSize (e: A.Expr): BOOLEAN;
	(* в константном выражении есть вызов SIZE(…) *)
		VAR i: INTEGER;
	BEGIN
		IF e = NIL THEN RETURN FALSE END;
		WITH e: A.CallExpr DO
			IF (e.callee IS A.Ident) & (e.callee(A.Ident).name^ = "SIZE") THEN RETURN TRUE END;
			FOR i := 0 TO e.args.len - 1 DO IF MentionsSize(e.args.Get(i)(A.Expr)) THEN RETURN TRUE END END;
			RETURN FALSE
		| e: A.BinOp DO RETURN MentionsSize(e.left) OR MentionsSize(e.right)
		| e: A.UnOp DO RETURN MentionsSize(e.operand)
		ELSE RETURN FALSE
		END
	END MentionsSize;

	(* --- вызовы методов импортных типов (TASK.md 13.10) ------------------------------- *)

	PROCEDURE (im: IMeth) Unimported (rec: T.Record; IN mname: ARRAY OF CHAR; OUT found: BOOLEAN): Str, NEW;
	(* запись rec — тип заглушки S, загруженной как зависимость (S не импортирован этим модулем): псевдопроцедура
		"S.T_M" добавляется к импортным (как в ImportStubs, без слоя аннотаций); имя S, занятое псевдонимом, — NIL *)
		VAR i, j: INTEGER; key, k2: ObvMap.Key; v, w: ANYPTR; x, y: LONGINT; s: ObvStubs.StubModule; pn, qn: Str;
			b: Builder; sp, pi: C.ProcInfo;
	BEGIN
		found := FALSE;
		FOR i := 0 TO im.loader.cache.Slots() - 1 DO
			IF im.loader.cache.At(i, key, v, x) & (v # NIL) THEN
				s := v(ObvStubs.StubModule);
				FOR j := 0 TO s.types.Slots() - 1 DO
					IF s.types.At(j, k2, w, y) & ((w = rec) OR (w IS T.Pointer) & (w(T.Pointer).target = rec)) THEN
						found := TRUE;
						b := ObvStr.NewBuilder(); b.Add(k2^); b.Char("_"); b.Add(mname); pn := b.Done();
						IF s.procs.Has(pn^) & ((im.m.importAliases = NIL) OR (im.m.importAliases.Index(s.name^) < 0)) THEN
							qn := C.Cat3(s.name^, ".", pn^);
							IF ~im.imported.Has(qn^) THEN
								sp := s.procs.Get(pn^)(C.ProcInfo);
								pi := C.NewProcInfo(qn, sp.line, sp.col);
								pi.params := sp.params; pi.ret := sp.ret; pi.consts := sp.consts; pi.types := sp.types;
								pi.contract := sp.contract; pi.isImported := TRUE; pi.sourceName := qn; pi.noCallback := sp.contract.noCallback;
								pi.frame := StubFrame(s.name, s.vars, sp.params, sp.contract.modifies);
								im.imported.Put(qn^, pi);
								IF s.methods.Has(pn^) THEN im.kinds.Put(qn^, s.methods.Get(pn^)) END
							END;
							RETURN qn
						END
					END
				END
			END
		END;
		RETURN NIL
	END Unimported;

	PROCEDURE (im: IMeth) MethodOf (rec: T.Record; IN mname: ARRAY OF CHAR): Str, NEW;
	(* псевдопроцедура "L.T_M" метода mname записи rec или её ближайшего предка: T — имя (записи или указателя на
		неё) типа заглушки; метод, объявленный в этом модуле на пути вверх (не привязанный ObvCpLower), — NIL *)
		VAR n, i: INTEGER; key: ObvMap.Key; v: ANYPTR; x: LONGINT; types: Map; b: Builder; found, local: BOOLEAN; qn: Str;
	BEGIN
		IF im.p # NIL THEN types := im.p.types ELSE types := im.mi.types END;
		n := 0;
		WHILE (rec # NIL) & (n < 32) DO
			found := FALSE; local := FALSE;
			FOR i := 0 TO types.Slots() - 1 DO
				IF types.At(i, key, v, x) & ((v = rec) OR (v IS T.Pointer) & (v(T.Pointer).target = rec)) THEN
					found := TRUE;
					b := ObvStr.NewBuilder(); b.Add(key^); b.Char("_"); b.Add(mname);
					IF im.imported.Has(b.Done()^) THEN RETURN b.Done() END;
					IF im.procs.Has(b.Done()^) THEN local := TRUE END
				END
			END;
			IF local THEN RETURN NIL END;
			IF ~found THEN	(* тип модуля, который этот не импортирует (Fonts.Font поля TextModels.Attributes) *)
				qn := im.Unimported(rec, mname, found); IF qn # NIL THEN RETURN qn END;
				IF ~found THEN RETURN NIL END
			END;
			rec := rec.base; INC(n)
		END;
		RETURN NIL
	END MethodOf;

	PROCEDURE^ (im: IMeth) E (e: A.Expr): A.Expr, NEW;

	PROCEDURE (im: IMeth) CallRet (c: A.CallExpr): T.Type, NEW;
	(* тип результата вызова процедуры по имени (своей или импортной, в том числе псевдопроцедуры метода L.T_M) *)
		VAR x: ANYPTR;
	BEGIN
		IF ~(c.callee IS A.Ident) THEN RETURN NIL END;
		x := im.imported.Get(c.callee(A.Ident).name^);
		IF x = NIL THEN x := im.procs.Get(c.callee(A.Ident).name^) END;
		IF (x # NIL) & (x IS C.ProcInfo) THEN RETURN x(C.ProcInfo).ret END;
		RETURN NIL
	END CallRet;

	PROCEDURE (im: IMeth) Target (callee: A.Expr; OUT recv: A.Expr): Str, NEW;
	(* x.M (привязка по статическому типу x) или x.M^ (вызов базового метода: от базы записи x) *)
		VAR f: A.Field; t: T.Type; super: BOOLEAN; qn: Str; pi: C.ProcInfo; prm: T.Param; req: A.Expr; nl: A.NilLit;
			nc: A.Contract; l: A.List;
	BEGIN
		recv := NIL; super := FALSE;
		IF callee IS A.Deref THEN callee := callee(A.Deref).base; super := TRUE END;
		IF ~(callee IS A.Field) THEN RETURN NIL END;
		f := callee(A.Field);
		IF f.base IS A.CallExpr THEN	(* f().M: приёмник — результат вызова (c.ThisModel().NewReader) *)
			f.base := im.E(f.base); t := im.CallRet(f.base(A.CallExpr))
		ELSE t := DesignatorType(im.mi, im.p, f.base); IF ~Ok() THEN T.Reset(); RETURN NIL END
		END;
		IF (t # NIL) & (t IS T.Pointer) THEN t := t(T.Pointer).target END;
		IF (t = NIL) OR ~(t IS T.Record) THEN RETURN NIL END;
		IF super THEN t := t(T.Record).base; IF t = NIL THEN RETURN NIL END END;
		qn := im.MethodOf(t(T.Record), f.name^);
		IF qn = NIL THEN RETURN NIL END;
		IF ~im.done.Has(qn^) THEN	(* первый вызов: приёмник-указатель не NIL, вид привязки *)
			C.Incl(im.done, qn); pi := im.imported.Get(qn^)(C.ProcInfo);
			IF (pi.params.len > 0) & (pi.contract # NIL) THEN
				prm := pi.params.Get(0)(T.Param);
				IF ~prm.byVar & (prm.type IS T.Pointer) THEN
					NEW(nl); A.SetPos(nl, pi.line, pi.col);
					req := A.NewBinOp(C.S("#"), A.NewIdent(prm.name, pi.line, pi.col), nl, pi.line, pi.col);
					NEW(nc); nc^ := pi.contract^; l := A.NewList(); l.Add(req); l.AddAll(pi.contract.requires);
					nc.requires := l; pi.contract := nc
				END
			END;
			(* открытый (или без пометки): тело — любое переопределение, в том числе другого модуля (доверие,
				TCB.md) — контракт спецификации, полная рамка, вход в модуль снова; вызов базового x.M^ — тело
				известно, но его контракт в заглушке тот же (спецификация уточняется им) *)
			IF ~im.kinds.Has(qn^) OR (im.kinds.Get(qn^)(T.Name).s^ = "open") THEN pi.dynSpec := TRUE END
		END;
		recv := f.base; RETURN qn
	END Target;

	PROCEDURE^ (im: IMeth) List (l: A.List), NEW;

	PROCEDURE (im: IMeth) E (e: A.Expr): A.Expr, NEW;
		VAR i: INTEGER; se: A.SetElem; qn: Str; recv: A.Expr; ce: A.CallExpr; args: A.List;
	BEGIN
		IF e = NIL THEN RETURN NIL END;
		WITH e: A.Field DO e.base := im.E(e.base)
		| e: A.Index DO e.base := im.E(e.base); e.index := im.E(e.index)
		| e: A.Deref DO e.base := im.E(e.base)
		| e: A.TypeGuard DO
			e.base := im.E(e.base);
			IF (e.base IS A.Field) & ~im.mi.types.Has(e.typeName^) & ((im.p = NIL) OR ~im.p.types.Has(e.typeName^)) THEN
				qn := im.Target(e.base, recv);	(* x.M(y), разобранное как охрана типа *)
				IF qn # NIL THEN
					NEW(ce); A.SetPos(ce, e.line, e.col); ce.callee := A.NewIdent(qn, e.base.line, e.base.col);
					ce.args := A.NewList(); ce.args.Add(recv); ce.args.Add(A.NewIdent(e.typeName, e.line, e.col));
					RETURN ce
				END
			END
		| e: A.CallExpr DO
			FOR i := 0 TO e.args.len - 1 DO e.args.Set(i, im.E(e.args.Get(i)(A.Expr))) END;
			qn := im.Target(e.callee, recv);
			IF qn # NIL THEN
				args := A.NewList(); args.Add(im.E(recv)); args.AddAll(e.args);
				e.callee := A.NewIdent(qn, e.callee.line, e.callee.col); e.args := args
			ELSE e.callee := im.E(e.callee)
			END
		| e: A.BinOp DO e.left := im.E(e.left); e.right := im.E(e.right)
		| e: A.UnOp DO e.operand := im.E(e.operand)
		| e: A.SetLit DO
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); se.first := im.E(se.first); se.last := im.E(se.last)
			END
		ELSE
		END;
		RETURN e
	END E;

	PROCEDURE (im: IMeth) S (s: A.Stmt), NEW;
		VAR i: INTEGER; br: A.IfBranch; qn: Str; recv: A.Expr; args: A.List;
	BEGIN
		WITH s: A.Assign DO s.target := im.E(s.target); s.value := im.E(s.value)
		| s: A.CallStmt DO
			FOR i := 0 TO s.args.len - 1 DO s.args.Set(i, im.E(s.args.Get(i)(A.Expr))) END;
			qn := im.Target(s.callee, recv);
			IF qn # NIL THEN
				args := A.NewList(); args.Add(im.E(recv)); args.AddAll(s.args);
				s.callee := A.NewIdent(qn, s.callee.line, s.callee.col); s.args := args
			ELSE s.callee := im.E(s.callee)
			END
		| s: A.Assert DO s.cond := im.E(s.cond)
		| s: A.If DO
			FOR i := 0 TO s.branches.len - 1 DO
				br := s.branches.Get(i)(A.IfBranch); br.cond := im.E(br.cond); im.List(br.body)
			END;
			im.List(s.elseBody)
		| s: A.Case DO
			s.expr := im.E(s.expr);
			FOR i := 0 TO s.branches.len - 1 DO im.List(s.branches.Get(i)(A.CaseBranch).body) END;
			im.List(s.elseBody)
		| s: A.While DO s.cond := im.E(s.cond); im.List(s.body)
		| s: A.Repeat DO s.cond := im.E(s.cond); im.List(s.body)
		| s: A.For DO s.start := im.E(s.start); s.end := im.E(s.end); im.List(s.body)
		| s: A.Return DO s.value := im.E(s.value)
		| s: A.Loop DO im.List(s.body)
		ELSE
		END
	END S;

	PROCEDURE (im: IMeth) List (l: A.List), NEW;
		VAR i: INTEGER;
	BEGIN
		IF l = NIL THEN RETURN END;
		FOR i := 0 TO l.len - 1 DO im.S(l.Get(i)(A.Stmt)) END
	END List;

	PROCEDURE ResolveImportedMethods (m: A.Module; loader: ObvStubs.Loader; procs, importedProcs, kinds, globals, importedVars,
		types: Map);
	(* CP: x.M(...) / x.M^(...), x — импортного типа записи (или его расширения этого модуля без своего M):
		вызов псевдопроцедуры заглушки L.T_M(x, ...) (ObvStubGen; T — ближайший предок с M). Вид привязки — из
		(*@ method: open|closed *) заглушки: открытый — по контракту спецификации (T_M_Contract, если перенесена, иначе
		собственный) как dynSpec; закрытый (NEW, окончательный) — как импортная процедура. *)
		VAR im: IMeth; i: INTEGER; pd: A.ProcDecl; x: ANYPTR;
	BEGIN
		NEW(im); NEW(im.mi); im.mi.globals := globals; im.mi.importedVars := importedVars; im.mi.types := types;
		im.procs := procs; im.imported := importedProcs; im.kinds := kinds; im.done := C.NewSet(); im.m := m; im.loader := loader;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl); x := procs.Get(pd.name^);
			IF x # NIL THEN im.p := x(C.ProcInfo); im.List(pd.body) END
		END;
		im.p := NIL; im.List(m.body)
	END ResolveImportedMethods;

	PROCEDURE SpecCopy (e: A.Expr; from, to: A.Names; spec, procs, consts: Map; VAR ok: BOOLEAN): A.Expr;
	(* копия выражения контракта заглушки, параметр from[i] -> to[i]; любое другое свободное имя (константа, тип,
		переменная модуля заглушки) — ok := FALSE: предложение не переносится *)
		VAR i: INTEGER; id: A.Ident; f: A.Field; ix: A.Index; d: A.Deref; ce: A.CallExpr; bo: A.BinOp; uo: A.UnOp;
			sl: A.SetLit; se, se2: A.SetElem; oe: A.OldExpr; qe: A.QuantExpr; nf, nt: A.Names; x: ANYPTR; il: A.IntLit;
	BEGIN
		IF (e = NIL) OR ~ok THEN RETURN e END;
		WITH e: A.TypeRef DO RETURN e
		| e: A.Ident DO
			i := from.Index(e.name^);
			IF i >= 0 THEN id := A.NewIdent(to.Get(i), e.line, e.col); RETURN id END;
			IF consts # NIL THEN x := consts.Get(e.name^) ELSE x := NIL END;
			IF (x # NIL) & (x IS C.ConstValue) & (x(C.ConstValue).type.kind = T.int) THEN	(* целая константа заглушки — значение *)
				NEW(il); il.value := x(C.ConstValue).int; A.SetPos(il, e.line, e.col); RETURN il
			END;
			IF specCopyOwn THEN RETURN e END;	(* своя спецификация: имена модуля видны и переопределению *)
			ok := FALSE; RETURN e
		| e: A.Field DO NEW(f); f^ := e^; f.base := SpecCopy(e.base, from, to, spec, procs, consts, ok); RETURN f
		| e: A.Index DO
			NEW(ix); ix^ := e^; ix.base := SpecCopy(e.base, from, to, spec, procs, consts, ok); ix.index := SpecCopy(e.index, from, to, spec, procs, consts, ok);
			RETURN ix
		| e: A.Deref DO NEW(d); d^ := e^; d.base := SpecCopy(e.base, from, to, spec, procs, consts, ok); RETURN d
		| e: A.TypeGuard DO IF ~specCopyOwn THEN ok := FALSE END; RETURN e
		| e: A.CallExpr DO
			NEW(ce); ce^ := e^; ce.args := A.NewList();
			IF (e.callee IS A.Ident) & ~(e.callee IS A.TypeRef) & (from.Index(e.callee(A.Ident).name^) < 0)
				& (C.IsBuiltinFunction(e.callee(A.Ident).name^, procs) OR spec.Has(e.callee(A.Ident).name^)) THEN	(* LEN, ORD, функция спецификаций *)
			ELSE ce.callee := SpecCopy(e.callee, from, to, spec, procs, consts, ok)
			END;
			FOR i := 0 TO e.args.len - 1 DO ce.args.Add(SpecCopy(e.args.Get(i)(A.Expr), from, to, spec, procs, consts, ok)) END;
			RETURN ce
		| e: A.BinOp DO
			NEW(bo); bo^ := e^; bo.left := SpecCopy(e.left, from, to, spec, procs, consts, ok); bo.right := SpecCopy(e.right, from, to, spec, procs, consts, ok);
			RETURN bo
		| e: A.UnOp DO NEW(uo); uo^ := e^; uo.operand := SpecCopy(e.operand, from, to, spec, procs, consts, ok); RETURN uo
		| e: A.OldExpr DO NEW(oe); oe^ := e^; oe.inner := SpecCopy(e.inner, from, to, spec, procs, consts, ok); RETURN oe
		| e: A.QuantExpr DO
			nf := A.NewNames(); nt := A.NewNames();	(* связанные имена закрывают параметры *)
			FOR i := 0 TO from.len - 1 DO IF e.vars.Index(from.Get(i)^) < 0 THEN nf.Add(from.Get(i)); nt.Add(to.Get(i)) END END;
			FOR i := 0 TO e.vars.len - 1 DO nf.Add(e.vars.Get(i)); nt.Add(e.vars.Get(i)) END;
			NEW(qe); qe^ := e^; qe.domain := SpecCopy(e.domain, nf, nt, spec, procs, consts, ok); qe.body := SpecCopy(e.body, nf, nt, spec, procs, consts, ok);
			RETURN qe
		| e: A.SetLit DO
			NEW(sl); sl^ := e^; sl.elements := A.NewList();
			FOR i := 0 TO e.elements.len - 1 DO
				se := e.elements.Get(i)(A.SetElem); NEW(se2);
				se2.first := SpecCopy(se.first, from, to, spec, procs, consts, ok); se2.last := SpecCopy(se.last, from, to, spec, procs, consts, ok);
				sl.elements.Add(se2)
			END;
			RETURN sl
		ELSE RETURN e
		END
	END SpecCopy;

	PROCEDURE RecvNotNilClause (e: A.Expr; p: C.ProcInfo): BOOLEAN;
	(* «v # NIL», v — приёмник-указатель метода (CP добавляет его к контракту метода сам) *)
	BEGIN
		RETURN (p.params.len > 0) & (e IS A.BinOp) & (e(A.BinOp).op^ = "#") & (e(A.BinOp).left IS A.Ident)
			& (e(A.BinOp).left(A.Ident).name^ = p.params.Get(0)(T.Param).name^) & (e(A.BinOp).right IS A.NilLit)
	END RecvNotNilClause;

	PROCEDURE InheritImportedContracts (m: A.Module; loader: ObvStubs.Loader; procs, importedProcs, kinds, globals,
		importedVars, types, spec: Map; notes: A.List);
	(* CP: переопределение U_M метода импортного типа (ближайший предок с M — запись заглушки, псевдопроцедура L.T_M с
		контрактом; formal-module.md, раздел 11). Без своего контракта U_M наследует контракт базы (подтипизация
		Лисков): предусловие — допущение на входе U_M, постусловие — обязательство на выходе, и вызовы U_M по имени
		проверяют то же. Со своим контрактом — refines L.T_M: ObvVc.EmitOverride доказывает подтипизацию. Предложения
		с именами заглушки, кроме параметров (константы, типы, переменные), не переносятся *)
		VAR im: IMeth; i, j: INTEGER; pd: A.ProcDecl; x: ANYPTR; p, sp: C.ProcInfo; t: T.Type; qn: Str; from, to: A.Names;
			e: A.Expr; ok: BOOLEAN; req, ens: A.List; b: Builder;
	BEGIN
		NEW(im); NEW(im.mi); im.mi.globals := globals; im.mi.importedVars := importedVars; im.mi.types := types;
		im.procs := procs; im.imported := importedProcs; im.kinds := kinds; im.done := C.NewSet(); im.m := m; im.loader := loader;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl); x := procs.Get(pd.name^);
			IF (pd.method # NIL) & (pd.refines = NIL) & (x # NIL) THEN
				p := x(C.ProcInfo); im.p := p; t := NIL;
				IF p.params.len > 0 THEN t := p.params.Get(0)(T.Param).type END;
				IF (t # NIL) & (t IS T.Pointer) THEN t := t(T.Pointer).target END;
				qn := NIL;
				IF (t # NIL) & (t IS T.Record) & (t(T.Record).base # NIL) THEN qn := im.MethodOf(t(T.Record).base, pd.method^) END;
				IF ~Ok() THEN T.Reset(); qn := NIL END;
				IF qn # NIL THEN x := importedProcs.Get(qn^) ELSE x := NIL END;
				IF (x # NIL) & (x(C.ProcInfo).contract # NIL) & (x(C.ProcInfo).params.len = p.params.len)
					& ((x(C.ProcInfo).contract.requires.len > 0) OR (x(C.ProcInfo).contract.ensures.len > 0)) THEN
					sp := x(C.ProcInfo);
					IF (p.contract.ensures.len > 0) OR (p.contract.requires.len > 1)
						OR (p.contract.requires.len = 1) & ~RecvNotNilClause(p.contract.requires.Get(0)(A.Expr), p) THEN p.refines := qn
					ELSE
						from := A.NewNames(); to := A.NewNames();
						FOR j := 0 TO p.params.len - 1 DO from.Add(sp.params.Get(j)(T.Param).name); to.Add(p.params.Get(j)(T.Param).name) END;
						req := p.contract.requires.Copy(); ens := A.NewList();	(* приёмник # NIL (CP) остаётся *)
						FOR j := 0 TO sp.contract.requires.len - 1 DO
							ok := TRUE; e := SpecCopy(sp.contract.requires.Get(j)(A.Expr), from, to, spec, procs, sp.consts, ok);
							IF ok THEN A.SetPos(e, p.line, p.col); req.Add(e) END
						END;
						FOR j := 0 TO sp.contract.ensures.len - 1 DO
							ok := TRUE; e := SpecCopy(sp.contract.ensures.Get(j)(A.Expr), from, to, spec, procs, sp.consts, ok);
							IF ok THEN A.SetPos(e, p.line, p.col); ens.Add(e) END
						END;
						b := ObvStr.NewBuilder(); b.AddStr(p.name); b.Add(": contract inherited from "); b.AddStr(qn);
						IF req.len + ens.len < p.contract.requires.len + sp.contract.requires.len + sp.contract.ensures.len THEN
							b.Add(" (clauses naming stub constants, types or variables dropped)")
						END;
						p.contract.requires := req; p.contract.ensures := ens;
						notes.Add(T.Box(b.Done()))
					END
				END
			END
		END
	END InheritImportedContracts;

	PROCEDURE InheritOwnContracts (m: A.Module; procs, spec: Map; notes: A.List);
	(* CP, открытая задача 5: переопределение U_M метода своего модуля (refines — спецификация T_M_Contract ближайшего
		предка, ObvCpLower.LinkContracts) без своего контракта (только приёмник # NIL) наследует контракт спецификации,
		как переопределение импортного метода (InheritImportedContracts): предусловие — допущение на входе U_M,
		постусловие — обязательство на выходе (тело проверяется против контракта базы), вызовы U_M по имени — по нему же.
		Со своим контрактом — refines остаётся: ObvVc.EmitOverride доказывает подтипизацию. *)
		VAR i, j: INTEGER; pd: A.ProcDecl; x: ANYPTR; p, sp: C.ProcInfo; from, to: A.Names; e: A.Expr; ok: BOOLEAN; req, ens: A.List;
			b: Builder;
	BEGIN
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl); x := procs.Get(pd.name^);
			IF (pd.method # NIL) & (pd.refines # NIL) & (x # NIL) & (x(C.ProcInfo).contract # NIL) THEN
				p := x(C.ProcInfo); x := procs.Get(pd.refines^);
				IF (x # NIL) & (x(C.ProcInfo).contract # NIL) & (x(C.ProcInfo).params.len = p.params.len) THEN
					sp := x(C.ProcInfo);
					IF (p.contract.ensures.len = 0) & ((p.contract.requires.len = 0)
						OR (p.contract.requires.len = 1) & RecvNotNilClause(p.contract.requires.Get(0)(A.Expr), p))
						& ((sp.contract.ensures.len > 0) OR (sp.contract.requires.len > 1)
							OR (sp.contract.requires.len = 1) & ~RecvNotNilClause(sp.contract.requires.Get(0)(A.Expr), sp)) THEN
						from := A.NewNames(); to := A.NewNames();
						FOR j := 0 TO p.params.len - 1 DO from.Add(sp.params.Get(j)(T.Param).name); to.Add(p.params.Get(j)(T.Param).name) END;
						req := p.contract.requires.Copy(); ens := A.NewList(); specCopyOwn := TRUE;
						FOR j := 0 TO sp.contract.requires.len - 1 DO
							e := sp.contract.requires.Get(j)(A.Expr);
							IF ~RecvNotNilClause(e, sp) THEN ok := TRUE; e := SpecCopy(e, from, to, spec, procs, NIL, ok); req.Add(e) END
						END;
						FOR j := 0 TO sp.contract.ensures.len - 1 DO
							ok := TRUE; e := SpecCopy(sp.contract.ensures.Get(j)(A.Expr), from, to, spec, procs, NIL, ok); ens.Add(e)
						END;
						specCopyOwn := FALSE;
						p.contract.requires := req; p.contract.ensures := ens; p.refines := NIL;
						b := ObvStr.NewBuilder(); b.AddStr(p.name); b.Add(": contract inherited from "); b.AddStr(sp.name);
						notes.Add(T.Box(b.Done()))
					END
				END
			END
		END
	END InheritOwnContracts;

	PROCEDURE AnalyzeImpl (m: A.Module; filename: Str; loader: ObvStubs.Loader; VAR info: ModuleInfo);
		VAR system: BOOLEAN; ghostSpecs, notes, lifted, kept, records: A.List; constants, types, importedVars,
			importedProcs, opaque, moduleNames, globals, procs, names, helperNames, helperStubs, spec, declsByName,
			allowedGlobals, helperCalls, state, helperSet, locals: Map; lemmas: A.List;
			i, j: INTEGER; blk: A.Annotation; cd: A.ConstDecl; td: A.TypeDecl; vd: A.VarDecl; pd: A.ProcDecl;
			cv: C.ConstValue; vt: T.Type; lf: ObvScopes.Lifted; isp: IsProc; p, pinfo: C.ProcInfo; sorted: A.Names;
			fn: C.SpecFunction; key: ObvMap.Key; v: ANYPTR; x: LONGINT; b: Builder; hi: ObvHelpers.HelperInfo;
			err: ObvErrors.Error; eq: A.BinOp; res: A.ResultExpr; stub: ObvStubs.StubModule; plist: A.Names;
			rename: Map; impLem: A.List;
	BEGIN
		IF m.isDefinition THEN
			T.FailS("a DEFINITION module is an interface; pass it with --stubs", m.line, m.col); RETURN
		END;
		system := m.imports.Index("SYSTEM") >= 0;
		AttachLayerContracts(m); IF ~Ok() THEN RETURN END;
		ghostSpecs := InjectGhostFields(m); IF ~Ok() THEN RETURN END;
		constants := ObvMap.New(); types := ObvMap.New(); importedVars := ObvMap.New(); importedProcs := ObvMap.New();
		opaque := C.NewSet(); notes := A.NewList(); impMethods := ObvMap.New();
		impInvs := A.NewList(); impTrusted := A.NewNames(); impGhosts := ObvMap.New(); impInit := ObvMap.New();
		ImportStubs(m, loader, constants, types, importedVars, importedProcs, opaque, notes); IF ~Ok() THEN RETURN END;
		kept := A.NewList();
		FOR i := 0 TO m.annotations.len - 1 DO
			blk := m.annotations.Get(i)(A.Annotation);
			IF (blk.target # NIL) & ~importedProcs.Has(blk.target^) THEN
				T.FailB(C.Msg("annotation layer: no imported procedure ", blk.target, ""), blk.line, blk.col); RETURN
			END;
			IF blk.target = NIL THEN kept.Add(blk) END
		END;
		m.annotations := kept;
		records := A.NewList();
		FOR i := 0 TO loader.cache.Slots() - 1 DO
			IF loader.cache.At(i, key, v, x) & (v # NIL) THEN records.AddAll(v(ObvStubs.StubModule).records) END
		END;
		moduleNames := C.NewSet();
		FOR i := 0 TO m.consts.len - 1 DO
			cd := m.consts.Get(i)(A.ConstDecl);
			CheckName(cd.name, cd.line, cd.col, moduleNames, "constant"); IF ~Ok() THEN RETURN END;
			C.constTypes := types; C.constVars := A.NewList(); C.constVars.Add(importedVars);
			cv := C.ConstEval(cd.expr, constants); C.constTypes := NIL; C.constVars := NIL;
			IF ~Ok() & C.cpDialect & MentionsSize(cd.expr) THEN
				T.SetErr(NIL)	(* SIZE записи (раскладка не моделируется): константа без значения — её имя не объявлено, и
					любое её использование — ошибка семантики; неиспользуемая на код не влияет (ADR 0012 п. 48) *)
			ELSIF ~Ok() THEN RETURN
			ELSE constants.Put(cd.name^, cv)
			END
		END;
		FOR i := 0 TO m.types.len - 1 DO
			td := m.types.Get(i)(A.TypeDecl); CheckName(td.name, td.line, td.col, moduleNames, "type"); IF ~Ok() THEN RETURN END
		END;
		C.ResolveTypeSection(m.types, types, constants, "", NIL); IF ~Ok() THEN RETURN END;
		globals := ObvMap.New();
		FOR i := 0 TO m.vars.len - 1 DO
			vd := m.vars.Get(i)(A.VarDecl);
			CheckName(vd.name, vd.line, vd.col, moduleNames, "variable"); IF ~Ok() THEN RETURN END;
			C.constVars := A.NewList(); C.constVars.Add(globals); C.constVars.Add(importedVars);
			vt := C.ResolveTypeExpr(vd.type, types, constants, FALSE, C.Cat("variable ", vd.name^), NIL); C.constVars := NIL;
			IF ~Ok() THEN RETURN END;
			globals.Put(vd.name^, C.NewVar(vd.name, vt, vd.line, vd.col, TRUE));
			globals.Get(vd.name^)(C.VarInfo).writable := vd.writable
		END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl); CheckName(pd.name, pd.line, pd.col, moduleNames, "procedure"); IF ~Ok() THEN RETURN END
		END;
		names := C.NewSet(); C.InclKeys(names, moduleNames); C.InclKeys(names, importedProcs); C.InclKeys(names, constants);
		C.InclKeys(names, types);
		lifted := ObvScopes.LiftProcedures(m.procs, names);
		m.procs := A.NewList();
		FOR i := 0 TO lifted.len - 1 DO m.procs.Add(lifted.Get(i)(ObvScopes.Lifted).decl) END;
		NEW(isp); isp.names := C.NewSet();
		FOR i := 0 TO m.procs.len - 1 DO C.Incl(isp.names, m.procs.Get(i)(A.ProcDecl).name) END;
		C.InclKeys(isp.names, importedProcs);
		FOR i := 0 TO m.procs.len - 1 DO ObvScopes.CallsMisparsedAsGuards(m.procs.Get(i)(A.ProcDecl).body, isp) END;
		ObvScopes.CallsMisparsedAsGuards(m.body, isp);
		procs := ObvMap.New();
		cvModule := A.NewList(); cvModule.Add(globals); cvModule.Add(importedVars);
		FOR i := 0 TO lifted.len - 1 DO
			lf := lifted.Get(i)(ObvScopes.Lifted);
			p := FirstPass(lf.decl, lf.parent, constants, types, procs); IF ~Ok() THEN cvModule := NIL; RETURN END;
			procs.Put(lf.decl.name^, p)
		END;
		cvModule := NIL;
		IF C.cpDialect THEN ResolveImportedMethods(m, loader, procs, importedProcs, impMethods, globals, importedVars, types) END;
		declsByName := ObvMap.New();
		FOR i := 0 TO m.procs.len - 1 DO pd := m.procs.Get(i)(A.ProcDecl); IF procs.Has(pd.name^) THEN declsByName.Put(pd.name^, pd) END END;
		helperNames := FindHelperProcedures(m, procs, TRUE); IF ~Ok() THEN RETURN END;
		IF C.cpDialect THEN DropBadHelpers(helperNames, procs) END;
		sorted := C.SortedKeys(helperNames);
		helperStubs := ObvMap.New();
		FOR i := 0 TO sorted.len - 1 DO
			p := procs.Get(sorted.Get(i)^)(C.ProcInfo);
			IF p.ret # NIL THEN
				NEW(fn); fn.name := sorted.Get(i); fn.params := p.params.Copy(); fn.ret := p.ret; fn.line := p.line; fn.col := p.col;
				fn.kind := C.S("helper"); fn.derivedText := C.S("");
				helperStubs.Put(fn.name^, fn)
			END
		END;
		FOR i := 0 TO sorted.len - 1 DO
			p := procs.Get(sorted.Get(i)^)(C.ProcInfo);
			IF p.ret = NIL THEN
				T.FailB(C.Msg("procedure ", sorted.Get(i), " is used as a specification helper but is not a function procedure"),
					p.line, p.col);
				RETURN
			END
		END;
		spec := CollectSpecFunctions(m, moduleNames, types, constants, helperStubs); IF ~Ok() THEN RETURN END;
		FOR i := 0 TO loader.cache.Slots() - 1 DO	(* функции спецификаций заглушек: в контрактах импортных процедур *)
			IF loader.cache.At(i, key, v, x) & (v # NIL) THEN
				stub := v(ObvStubs.StubModule);
				FOR j := 0 TO stub.specs.Slots() - 1 DO
					IF stub.specs.At(j, key, v, x) THEN
						fn := v(C.SpecFunction);
						IF spec.Has(key^) OR moduleNames.Has(key^) OR procs.Has(key^) OR importedProcs.Has(key^) THEN
							b := C.Msg("specification function ", fn.name, " of stub "); b.AddStr(stub.name);
							b.Add(" collides with an identifier of this module"); T.FailB(b, m.line, m.col); RETURN
						END;
						spec.Put(key^, fn)
					END
				END
			END
		END;
		lemmas := CollectLemmas(m, moduleNames, types, constants, spec, procs); IF ~Ok() THEN RETURN END;
		IF loader.cache.Count() > 0 THEN	(* леммы заглушек (открытая задача 6) — первыми: свои леммы могут на них опираться *)
			impLem := A.NewList();
			FOR i := 0 TO loader.cache.Slots() - 1 DO
				IF loader.cache.At(i, key, v, x) & (v # NIL) & (v(ObvStubs.StubModule).lemmas # NIL) THEN impLem.AddAll(v(ObvStubs.StubModule).lemmas) END
			END;
			IF impLem.len > 0 THEN impLem.AddAll(lemmas); lemmas := impLem END
		END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl); v := procs.Get(pd.name^);
			IF v # NIL THEN
				p := v(C.ProcInfo);
				plist := A.NewNames();
				FOR j := 0 TO p.params.len - 1 DO plist.Add(p.params.Get(j)(T.Param).name) END;
				FOR j := 0 TO p.locals.Slots() - 1 DO IF p.locals.At(j, key, v, x) THEN plist.Add(C.S(key^)) END END;
				FOR j := 0 TO plist.len - 1 DO
					IF spec.Has(plist.Get(j)^) & Ok() THEN
						T.FailB(C.Msg("local identifier ", plist.Get(j), " collides with a specification function"), p.line, p.col)
					END
				END;
				IF ~Ok() THEN RETURN END;
				IF pd.annotations.len = 0 THEN	(* контракт пуст; множества имён на каждую процедуру — n² (CtlExcel9) *)
					p.contract := C.BuildContract(p.name, pd.annotations, p.params, C.NewSet(), p.consts, C.NewSet(), p.ret # NIL,
						C.NewSet(), system, spec, NIL)
				ELSE
					allowedGlobals := C.NewSet(); C.InclKeys(allowedGlobals, globals); C.InclKeys(allowedGlobals, p.outer);
					C.InclKeys(allowedGlobals, importedVars);
					locals := C.NewSet(); C.InclKeys(locals, p.locals);
					IF pd.renameMap # NIL THEN rename := pd.renameMap(Map) ELSE rename := NIL END;
					p.contract := C.BuildContract(p.name, pd.annotations, p.params, allowedGlobals, p.consts, locals, p.ret # NIL,
						TypeNames(p.types), system, spec, rename);
					(* CP: (*@ ensures *) в исходнике — явный контракт, как слой аннотаций: --safety проверяет его на выходе
						(иначе заглушка из исходника, ObvStubGen, переносила бы непроверенное постусловие; ADR 0012 п. 58) *)
					IF sourceSummary & Ok() THEN p.contract.summaryEnsures := p.contract.ensures.Copy() END
				END;
				IF ~Ok() THEN RETURN END;
				p.noCallback := p.contract.noCallback
			END
		END;
		IF C.cpDialect THEN
			InheritImportedContracts(m, loader, procs, importedProcs, impMethods, globals, importedVars, types, spec, notes);
			IF Ok() THEN InheritOwnContracts(m, procs, spec, notes) END;
			IF ~Ok() THEN RETURN END
		END;
		FOR i := 0 TO importedProcs.Slots() - 1 DO
			IF importedProcs.At(i, key, v, x) THEN procs.Put(key^, v) END
		END;
		helperCalls := ObvMap.New(); helperSet := C.NewSet(); C.InclKeys(helperSet, helperStubs);
		FOR i := 0 TO helperStubs.Slots() - 1 DO
			IF helperStubs.At(i, key, v, x) THEN
				fn := v(C.SpecFunction); p := procs.Get(key^)(C.ProcInfo);
				hi := ObvHelpers.Analyze(p, helperSet, p.consts); IF ~Ok() THEN RETURN END;
				fn.derivedBody := hi.derivedBody; fn.derivedLoop := hi.derivedLoop; fn.derivedText := hi.derivedText;
				helperCalls.Put(key^, hi.calls);
				IF fn.explicit THEN
					NEW(res); A.SetPos(res, fn.line, fn.col);
					p.contract.helperEquivalence := A.NewBinOp(C.S("="), res, fn.body, fn.line, fn.col)
				ELSE fn.body := hi.derivedBody
				END
			END
		END;
		state := ObvMap.New(); sorted := C.SortedKeys(helperCalls);
		FOR i := 0 TO sorted.len - 1 DO VisitHelper(sorted.Get(i), helperCalls, procs, state) END;
		IF ~Ok() THEN RETURN END;
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF procs.Has(pd.name^) THEN ObvRoles.ValidateBody(pd.body, err); IF err # NIL THEN T.SetErr(err); RETURN END END
		END;
		NEW(info);
		info.name := m.name; info.filename := filename; info.constants := constants; info.types := types;
		info.globals := globals; info.procs := procs; info.imports := m.imports;
		info.typeInvariants := A.NewList(); info.invariantProcs := ObvMap.New();
		info.specFunctions := spec; info.helperProcs := helperSet; info.importedVars := importedVars; info.lemmas := lemmas;
		info.opaqueImports := opaque; info.unsupported := ObvMap.New(); info.importedRecords := records;
		info.stubNotes := notes; info.moduleInvariants := A.NewList(); info.globalInvariants := A.NewList();
		info.trustedInvariants := A.NewList(); info.exportedInvs := A.NewList(); info.importInvariants := impInvs; info.trusted := impTrusted; info.stubGhosts := impGhosts; info.stubInitFields := impInit;
		info.objectInvariants := A.NewList();
		TypeInvariants(m, types, constants, globals, procs, spec, system, info.typeInvariants, info.invariantProcs);
		IF ~Ok() THEN RETURN END;
		info.privateFields := PrivateFields(m, types);
		ModuleAnnotations(m, types, constants, globals, spec, system, info); IF ~Ok() THEN RETURN END;
		pinfo := C.NewProcInfo(C.S("<module>"), m.line, m.col);
		pinfo.consts := constants; pinfo.types := types; pinfo.body := m.body; pinfo.isModuleBody := TRUE;
		info.moduleBody := pinfo; info.closeBody := m.close;
		info.procOrder := A.NewNames();
		FOR i := 0 TO m.procs.len - 1 DO
			pd := m.procs.Get(i)(A.ProcDecl);
			IF ~info.invariantProcs.Has(pd.name^) & procs.Has(pd.name^) & ~pd.dynSpec THEN info.procOrder.Add(pd.name) END
		END;
		info.ghostOwners := ResolveGhostOwners(ghostSpecs, types); IF ~Ok() THEN RETURN END;
		FOR i := 0 TO procs.Slots() - 1 DO	(* modifies: своих процедур *)
			IF procs.At(i, key, v, x) & (~v(C.ProcInfo).isImported OR v(C.ProcInfo).ownSpec) & (v(C.ProcInfo).contract # NIL) THEN
				v(C.ProcInfo).frame := OwnFrame(info, v(C.ProcInfo)); IF ~Ok() THEN RETURN END
			END
		END;
		ComputeEffects(info)
	END AnalyzeImpl;

	PROCEDURE Analyze* (mod: A.Module; filename: Str; loader: ObvStubs.Loader; OUT info: ModuleInfo);
	(** analyze_module (lenient = False, asserts_make_helpers = TRUE); ошибка — T.err, info = NIL. *)
	BEGIN
		info := NIL; T.Reset(); C.ResetCarriers;
		AnalyzeImpl(mod, filename, loader, info);
		IF ~Ok() THEN info := NIL END
	END Analyze;

BEGIN
	ObvStubs.specHook := StubSpecs; ObvStubs.lemmaHook := StubLemmas

END ObvSema.
