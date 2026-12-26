MODULE ObvAst;
(** AST подмножества Oberon-07 (oberon_ast.py). Узлы — расширения Node
	с позицией (line, col); списки — List (элементы ANYPTR, доступ через
	охрану типа) и Names (строки). Contract заполняет семантика (M3). *)

	IMPORT ObvStr;

	CONST
		minCap = 4;

	TYPE
		Str* = ObvStr.Str;

		List* = POINTER TO RECORD
			len-: INTEGER;
			a: POINTER TO ARRAY OF ANYPTR
		END;

		Names* = POINTER TO EXTENSIBLE RECORD
			len-: INTEGER;
			a: POINTER TO ARRAY OF Str
		END;

		Node* = POINTER TO ABSTRACT RECORD
			line*, col*: INTEGER
		END;

		(* выражения *)
		Expr* = POINTER TO ABSTRACT RECORD (Node) END;
		IntLit* = POINTER TO RECORD (Expr) value*: LONGINT END;
		BoolLit* = POINTER TO RECORD (Expr) value*: BOOLEAN END;
		CharLit* = POINTER TO RECORD (Expr) value*: INTEGER END;	(** 41X *)
		StrLit* = POINTER TO RECORD (Expr) value*: Str END;
		RealLit* = POINTER TO RECORD (Expr) text*: Str END;
		NilLit* = POINTER TO RECORD (Expr) END;
		SetElem* = POINTER TO RECORD first*, last*: Expr END;	(** last = NIL: один элемент *)
		SetLit* = POINTER TO RECORD (Expr) elements*: List END;	(** of SetElem *)
		Deref* = POINTER TO RECORD (Expr) base*: Expr END;
		TypeGuard* = POINTER TO RECORD (Expr) base*: Expr; typeName*: Str END;
		Ident* = POINTER TO EXTENSIBLE RECORD (Expr) name*: Str END;
		TypeRef* = POINTER TO RECORD (Ident) type*: ANYPTR END;	(** имя типа справа от IS в контракте заглушки: тип разрешён
			в контексте модуля заглушки (ObvTypes.Type), вызывающий модуль может его не импортировать *)
		Field* = POINTER TO RECORD (Expr) base*: Expr; name*: Str END;
		Index* = POINTER TO RECORD (Expr) base*, index*: Expr END;
		CallExpr* = POINTER TO RECORD (Expr) callee*: Expr; args*: List END;
		BinOp* = POINTER TO RECORD (Expr) op*: Str; left*, right*: Expr END;	(** op — вид лексемы: "+", "DIV", "->", ... *)
		UnOp* = POINTER TO RECORD (Expr) op*: Str; operand*: Expr END;
		OldExpr* = POINTER TO RECORD (Expr) inner*: Expr END;
		QuantExpr* = POINTER TO RECORD (Expr) kind*: Str; vars*: Names; domain*, body*: Expr END;	(** kind "forall"/"exists" *)
		ResultExpr* = POINTER TO RECORD (Expr) END;

		(* типы и объявления *)
		TypeExpr* = POINTER TO ABSTRACT RECORD (Node) END;
		NamedType* = POINTER TO RECORD (TypeExpr) name*: Str END;
		ArrayType* = POINTER TO RECORD (TypeExpr) lengths*: List; elem*: TypeExpr END;	(** lengths: Expr или NIL (открытый) *)
		FieldDecl* = POINTER TO RECORD (Node) name*: Str; type*: TypeExpr; exported*, readOnly*: BOOLEAN END;	(** readOnly — CP f-: только для чтения вне модуля *)
		RecordType* = POINTER TO RECORD (TypeExpr) fields*: List; base*: Str END;	(** base = NIL: нет базы *)
		PointerType* = POINTER TO RECORD (TypeExpr) target*: TypeExpr END;
		ProcType* = POINTER TO RECORD (TypeExpr) params*: List; returnType*: TypeExpr END;
		ConstDecl* = POINTER TO RECORD (Node) name*: Str; expr*: Expr; exported*: BOOLEAN END;
		TypeDecl* = POINTER TO RECORD (Node) name*: Str; type*: TypeExpr; exported*: BOOLEAN; annotations*: List END;
		VarDecl* = POINTER TO RECORD (Node) name*: Str; type*: TypeExpr; exported*: BOOLEAN; writable*: BOOLEAN END;	(** writable — CP x*: пишут и другие модули *)
		Param* = POINTER TO RECORD (Node) name*: Str; type*: TypeExpr; byVar*, inMode*: BOOLEAN END;	(** inMode — CP IN (значение, но запись сохраняет динамический тип) *)
		Annotation* = POINTER TO RECORD
			content*: Str;
			line*, col*: INTEGER;
			target*: Str	(** слой аннотаций: (*@ procedure Name ... *), иначе NIL *)
		END;

		(* операторы *)
		Stmt* = POINTER TO ABSTRACT RECORD (Node) END;
		Assign* = POINTER TO RECORD (Stmt) target*, value*: Expr END;
		CallStmt* = POINTER TO RECORD (Stmt) callee*: Expr; args*: List END;
		Assert* = POINTER TO RECORD (Stmt) cond*, trap*: Expr; tag*: Str; ghost*: BOOLEAN;
			code*: INTEGER	(** код трапа ASSERT(c, n) в --dialect cp (ObvRolesCP), 0 — нет *)
		END;	(** tag = NIL: без тега *)
		IfBranch* = POINTER TO RECORD cond*: Expr; body*: List END;
		If* = POINTER TO RECORD (Stmt) branches*: List; elseBody*: List END;
		LoopAnnotation* = POINTER TO RECORD
			variant*: Expr;
			variantLine*, variantCol*: INTEGER;
			invariants*: List;
			pureNoVariant*: BOOLEAN	(** M3, pure.py *)
		END;
		While* = POINTER TO RECORD (Stmt) cond*: Expr; body*: List; loopAnnotation*: LoopAnnotation;
			fromFor*: BOOLEAN	(** --dialect cp: FOR с досрочным выходом (ObvCpLower): инварианты головы в loopAnnotation, цикл конечен *)
		END;
		CaseLabel* = POINTER TO RECORD start*, end*: Expr END;
		CaseBranch* = POINTER TO RECORD (Node) labels*, body*: List END;
		Case* = POINTER TO RECORD (Stmt) expr*: Expr; branches*, elseBody*: List; hasElse*: BOOLEAN END;
		For* = POINTER TO RECORD (Stmt) var*: Ident; start*, end*, step*: Expr; body*: List; loopAnnotation*: LoopAnnotation END;
		Repeat* = POINTER TO RECORD (Stmt) body*: List; cond*: Expr; loopAnnotation*: LoopAnnotation END;
		Return* = POINTER TO RECORD (Stmt) value*: Expr END;
		(* Component Pascal (--dialect cp): разбор даёт эти узлы, ObvCpLower сводит их к Oberon-07 *)
		Loop* = POINTER TO RECORD (Stmt) body*: List END;
		Exit* = POINTER TO RECORD (Stmt) END;
		WithBranch* = POINTER TO RECORD var*: Ident; typeName*: Str; body*: List END;
		With* = POINTER TO RECORD (Stmt) branches*, elseBody*: List; hasElse*: BOOLEAN END;	(** of WithBranch *)

		ProcDecl* = POINTER TO RECORD (Node)
			name*: Str;
			params*: List;
			returnType*: TypeExpr;
			consts*, types*, vars*, body*, annotations*: List;
			exported*: BOOLEAN;
			nested*: List;
			headingOnly*: BOOLEAN;
			isCode*: BOOLEAN;	(** CP: PROCEDURE [code] P … байты; — тела нет, вызов — как импортной без контракта *)
			sourceName*: Str;	(** M3, scopes.py: имя в источнике у поднятой процедуры *)
			renameMap*: ANYPTR;	(** M3: ObvMap имя -> внутреннее имя (rename_map) *)
			dynSpec*: BOOLEAN;	(** CP: T_M_Contract — спецификация динамически связанного метода T.M (тела нет; ObvCpLower.LinkContracts) *)
			autoSpec*: BOOLEAN;	(** dynSpec, скопированная из контракта самого открытого метода T_M *)
			havocSpec*: BOOLEAN;	(** dynSpec без предложений: открытый метод без контракта, вызов — неизвестный код *)
			refines*: Str;	(** CP: переопределение — имя спецификации T_M_Contract, которую оно должно уточнять *)
			frameSpecs*: Names;	(** CP: метод T_M с телом — все спецификации U_M_Contract на пути от T вверх (не havocSpec); рамка
				каждой (modifies) должна покрывать рамку T_M (ObvVc.CheckSpecFrames, TASK.md 18) *)
			method*: Str	(** CP: метод T_M — имя метода M (ObvCpLower.LinkContracts), иначе NIL *)
		END;

		Module* = POINTER TO RECORD (Node)
			name*: Str;
			imports*: Names;
			consts*, types*, vars*, procs*, body*: List;
			importAliases*, importReals*: Names;	(** import_map: alias -> модуль *)
			isDefinition*: BOOLEAN;
			close*: List;	(** --dialect cp: операторы CLOSE (не проверяются; их записи глобалов видит ObvModInv); NIL — нет *)
			annotations*: List
		END;

		Contract* = POINTER TO RECORD
			requires*, ensures*, summaryEnsures*, inferredEnsures*: List;
			helperEquivalence*: Expr;
			modular*: BOOLEAN;	(** слой «calls: contract»: вызовы в --safety — по контракту, не встраиванием *)
			noCallback*: BOOLEAN;	(** nocallback / Formal.NoCallback: процедура синхронно не зовёт чужой код (процедурные значения,
				методы, импорт без nocallback) — может только сохранить переданную процедуру (formal-module.md, раздел 17) *)
			modifies*: List;	(** modifies: / Formal.Modifies — заявленная рамка (A.Expr: глобал, обозначение через указатель, HEAP, MEMORY); NIL — не заявлена *)
			decreases*: List	(** decreases: / Formal.Decreases на верхнем уровне тела — мера рекурсии процедуры (TASK.md 13.9):
				компоненты лексикографического кортежа в порядке записи; NIL или пусто — меры нет *)
		END;

	(* List *)


	VAR
		ops-: LONGINT;	(** обращений List.Get / Names.Get с запуска: детерминированная мера работы (ADR 0012 п. 54, ObvVc.Work) *)

	PROCEDURE NewList* (): List;
		VAR l: List;
	BEGIN
		NEW(l); NEW(l.a, minCap); l.len := 0;
		RETURN l
	END NewList;

	PROCEDURE (l: List) Add* (x: ANYPTR), NEW;
		VAR na: POINTER TO ARRAY OF ANYPTR; i: INTEGER;
	BEGIN
		IF l.len = LEN(l.a^) THEN
			NEW(na, 2 * l.len);
			FOR i := 0 TO l.len - 1 DO na[i] := l.a[i] END;
			l.a := na
		END;
		l.a[l.len] := x; INC(l.len)
	END Add;

	PROCEDURE (l: List) Get* (i: INTEGER): ANYPTR, NEW;
	BEGIN
		ASSERT((i >= 0) & (i < l.len), 20); INC(ops);
		RETURN l.a[i]
	END Get;

	PROCEDURE (l: List) Set* (i: INTEGER; x: ANYPTR), NEW;
	BEGIN
		ASSERT((i >= 0) & (i < l.len), 20);
		l.a[i] := x
	END Set;

	PROCEDURE (l: List) Clear*, NEW;
	BEGIN
		l.len := 0
	END Clear;

	PROCEDURE (l: List) Pop* (): ANYPTR, NEW;
	BEGIN
		ASSERT(l.len > 0, 20);
		DEC(l.len);
		RETURN l.a[l.len]
	END Pop;

	PROCEDURE (l: List) AddAll* (src: List), NEW;
		VAR i: INTEGER;
	BEGIN
		ASSERT(src # NIL, 20);
		FOR i := 0 TO src.len - 1 DO l.Add(src.a[i]) END
	END AddAll;

	PROCEDURE (l: List) Copy* (): List, NEW;
		VAR r: List;
	BEGIN
		r := NewList(); r.AddAll(l);
		RETURN r
	END Copy;

	(* Names *)

	PROCEDURE NewNames* (): Names;
		VAR n: Names;
	BEGIN
		NEW(n); NEW(n.a, minCap); n.len := 0;
		RETURN n
	END NewNames;

	PROCEDURE InitNames* (n: Names);
	(** пустой список для расширений Names (ObvIvl.Cursor) *)
	BEGIN
		NEW(n.a, minCap); n.len := 0
	END InitNames;

	PROCEDURE (n: Names) Add* (s: Str), NEW, EXTENSIBLE;
		VAR na: POINTER TO ARRAY OF Str; i: INTEGER;
	BEGIN
		ASSERT(s # NIL, 20);
		IF n.len = LEN(n.a^) THEN
			NEW(na, 2 * n.len);
			FOR i := 0 TO n.len - 1 DO na[i] := n.a[i] END;
			n.a := na
		END;
		n.a[n.len] := s; INC(n.len)
	END Add;

	PROCEDURE (n: Names) Get* (i: INTEGER): Str, NEW;
	BEGIN
		ASSERT((i >= 0) & (i < n.len), 20); INC(ops);
		RETURN n.a[i]
	END Get;

	PROCEDURE (n: Names) At* (i: INTEGER): Str, NEW;
	(** как Get, но вне меры работы ops (служебные проходы, которые не должны менять бюджеты: ObvIvl) *)
	BEGIN
		ASSERT((i >= 0) & (i < n.len), 20);
		RETURN n.a[i]
	END At;

	PROCEDURE (n: Names) Set* (i: INTEGER; s: Str), NEW;
	BEGIN
		ASSERT((i >= 0) & (i < n.len) & (s # NIL), 20);
		n.a[i] := s
	END Set;

	PROCEDURE (n: Names) Index* (IN s: ARRAY OF CHAR): INTEGER, NEW;
	(** Позиция s или -1. *)
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (i < n.len) & (n.a[i]^ # s) DO INC(i) END;
		IF i = n.len THEN i := -1 END;
		RETURN i
	END Index;

	PROCEDURE SetPos* (n: Node; line, col: INTEGER);
	BEGIN
		n.line := line; n.col := col
	END SetPos;

	PROCEDURE NewTypeRef* (name: Str; type: ANYPTR; line, col: INTEGER): TypeRef;
		VAR x: TypeRef;
	BEGIN
		NEW(x); x.name := name; x.type := type; x.line := line; x.col := col;
		RETURN x
	END NewTypeRef;

	PROCEDURE NewIdent* (name: Str; line, col: INTEGER): Ident;
		VAR x: Ident;
	BEGIN
		NEW(x); x.name := name; x.line := line; x.col := col;
		RETURN x
	END NewIdent;

	PROCEDURE NewBinOp* (op: Str; left, right: Expr; line, col: INTEGER): BinOp;
		VAR x: BinOp;
	BEGIN
		NEW(x); x.op := op; x.left := left; x.right := right; x.line := line; x.col := col;
		RETURN x
	END NewBinOp;

	PROCEDURE NewUnOp* (op: Str; operand: Expr; line, col: INTEGER): UnOp;
		VAR x: UnOp;
	BEGIN
		NEW(x); x.op := op; x.operand := operand; x.line := line; x.col := col;
		RETURN x
	END NewUnOp;

	PROCEDURE NewAnnotation* (content: Str; line, col: INTEGER): Annotation;
		VAR a: Annotation;
	BEGIN
		NEW(a); a.content := content; a.line := line; a.col := col; a.target := NIL;
		RETURN a
	END NewAnnotation;

END ObvAst.
