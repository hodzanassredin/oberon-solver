MODULE CodegenPtrInitFix;
(* Пилот «уровень 2» (docs/findings/codegen_amd64_pilot.md), ошибка А1 (FIXES.md active_bb, коммит c8c819df):
	срез DevCPCamd64.AllocAndInitPtrs1 после исправления (c8c819df, Dev/Mod/CPCamd64.cp).
	Код ветки обнуления указателей — без изменений текста, кроме:
	- поиск указателей (FindPtrs по proc.scope) и Sort вынесены: ptrTab и nofptrs — вход
	  (предусловие: убывающие смещения внутри кадра, как после Sort);
	- base := proc.conval.intval2 стал параметром base; условие ptrinit & (proc.scope # NIL) — истинно;
	- DevCPLamd64.MakeConst/MakeReg/GenMove/GenPush и AdjustStack — локальные модели машинного эффекта:
	  sp — смещение rsp от FP; push — rsp := rsp - 8 и 8 байт нулей по [rsp]; mov [BP + off], rax —
	  8 байт нулей по off; AdjustStack(v) — rsp := rsp + v. Обнулённые слоты пишутся в журнал zeroAt[0 .. nz-1]. *)

	IMPORT Formal;

	CONST
		MaxPtrs = 10; stackAllocLimit = 2048;
		ptrSlot = 8;	(* amd64: указатель и машинный слот стека — 8 байт *)
		Con = 3; Ind = 14; Reg = 18; Pointer = 13; AX = 0; BP = 5;

	TYPE
		Item = RECORD mode, form: INTEGER; offset, reg, scale: INTEGER END;	(* BYTE-поля DevCPLamd64.Item — INTEGER *)

	VAR
		ptrTab: ARRAY MaxPtrs OF INTEGER;
		sp, nz: INTEGER;	(* модель: rsp относительно FP; число обнулённых слотов *)
		zeroAt: ARRAY MaxPtrs OF INTEGER;	(* журнал: смещения обнулённых 8-байтных слотов *)

	(* --- модели DevCPLamd64 и AdjustStack --- *)

	PROCEDURE MakeConst (VAR x: Item; val: INTEGER; form: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Ensures(x.mode = Con) END;
		x.mode := Con; x.offset := val; x.form := form; x.scale := 0
	END MakeConst;

	PROCEDURE MakeReg (VAR x: Item; reg: INTEGER; form: INTEGER);
	BEGIN
		IF Formal.check THEN Formal.Ensures(x.mode = Reg) END;
		x.mode := Reg; x.reg := reg; x.form := form
	END MakeReg;

	PROCEDURE GenMove (VAR from, to: Item);	(* mov [BP + off], r64: 8 байт *)
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Ensures(Formal.Implies((0 <= k) & (k < MaxPtrs) & ((to.mode # Ind) OR (k # Formal.OldInt(nz))), zeroAt[k] = Formal.OldInt(zeroAt[k])));
			Formal.Requires((to.mode # Ind) OR (0 <= nz) & (nz < MaxPtrs));
			Formal.Ensures((sp = Formal.OldInt(sp)) & (to.mode = Formal.OldInt(to.mode)) & (to.offset = Formal.OldInt(to.offset)));
			Formal.Ensures(Formal.Implies(to.mode # Ind, nz = Formal.OldInt(nz)));
			Formal.Ensures(Formal.Implies(to.mode = Ind, (nz = Formal.OldInt(nz) + 1) & (zeroAt[Formal.OldInt(nz)] = to.offset)))
		END;
		IF to.mode = Ind THEN zeroAt[nz] := to.offset; INC(nz) END
	END GenMove;

	PROCEDURE GenPush (VAR src: Item);	(* push imm8 / push r64: rsp := rsp - 8, 8 байт *)
		VAR k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Ensures(Formal.Implies((0 <= k) & (k < MaxPtrs) & (k # Formal.OldInt(nz)), zeroAt[k] = Formal.OldInt(zeroAt[k])));
			Formal.Requires((0 <= nz) & (nz < MaxPtrs) & (sp > -1000000) & (sp < 1000000));
			Formal.Ensures((sp = Formal.OldInt(sp) - 8) & (nz = Formal.OldInt(nz) + 1));
			Formal.Ensures((zeroAt[Formal.OldInt(nz)] = sp) & (src.mode = Formal.OldInt(src.mode)))
		END;
		DEC(sp, 8); zeroAt[nz] := sp; INC(nz)
	END GenPush;

	PROCEDURE AdjustStack (val: INTEGER);	(* add rsp, val *)
	BEGIN
		IF Formal.check THEN Formal.Requires((sp > -1000000) & (sp < 1000000) & (val > -1000000) & (val < 1000000));
			Formal.Ensures(sp = Formal.OldInt(sp) + val)
		END;
		sp := sp + val
	END AdjustStack;

	(* --- срез AllocAndInitPtrs1 --- *)

	PROCEDURE AllocAndInitPtrs1 (base, size: INTEGER; VAR nofptrs: INTEGER);	(* needs AX *)
		VAR i, a, gaps: INTEGER; x, z: Item; k: Formal.GInt;
	BEGIN
		IF Formal.check THEN
			k := Formal.AnyInt();
			Formal.Requires((0 <= nofptrs) & (nofptrs <= MaxPtrs) & (base > -100000) & (base <= 0) & (size >= 0) & (size < 100000));
			Formal.Requires((sp = size + base) & (nz = 0));
			Formal.Requires(Formal.Implies((0 <= k) & (k < nofptrs), (base <= ptrTab[k]) & (ptrTab[k] + 8 <= size + base)));
			Formal.Requires(Formal.Implies((0 <= k) & (k + 1 < nofptrs), ptrTab[k] > ptrTab[k + 1]));
			(* каждый указатель обнулён ровно своим 8-байтным слотом, rsp — на дне кадра *)
			Formal.Ensures(Formal.Implies((0 <= k) & (k < nofptrs), zeroAt[k] = ptrTab[k]));
			Formal.Ensures(sp = base)
		END;
			IF (nofptrs > 0) & (nofptrs <= MaxPtrs) THEN
				i := 0; a := size + base; gaps := 0;
				WHILE i < nofptrs DO
					IF Formal.check THEN Formal.Invariant((0 <= i) & (i <= nofptrs)); Formal.Decreases(nofptrs - i) END;
					DEC(a, ptrSlot);
					IF a # ptrTab[i] THEN a := ptrTab[i]; INC(gaps) END;
					INC(i)
				END;
				IF a # base THEN INC(gaps) END;
				IF (gaps <= (nofptrs + 1) DIV 2) & (size < stackAllocLimit) THEN
					MakeConst(z, 0, Pointer);
					IF (nofptrs > 4) THEN x := z; MakeReg(z, AX, Pointer); GenMove(x, z) END;
					i := 0; a := size + base;
					WHILE i < nofptrs DO
						IF Formal.check THEN
							Formal.Invariant((0 <= i) & (i <= nofptrs) & (nz = i) & (z.mode # Ind));
							Formal.Invariant(sp = a);
							Formal.Invariant((i = 0) & (a = size + base) OR (i > 0) & (a = ptrTab[i - 1]));
							Formal.Invariant(Formal.Implies((0 <= k) & (k < i), zeroAt[k] = ptrTab[k]));
							Formal.Decreases(nofptrs - i)
						END;
						DEC(a, ptrSlot);
						IF a # ptrTab[i] THEN AdjustStack(ptrTab[i] - a); a := ptrTab[i] END;
						GenPush(z); INC(i)
					END;
					IF a # base THEN AdjustStack(base - a) END
				ELSE
					AdjustStack(-size);
					MakeConst(x, 0, Pointer); MakeReg(z, AX, Pointer); GenMove(x, z);
					x.mode := Ind; x.reg := BP; x.scale := 0; x.form := Pointer; i := 0; 
					WHILE i < nofptrs DO
						IF Formal.check THEN
							Formal.Invariant((0 <= i) & (i <= nofptrs) & (nz = i) & (sp = base) & (x.mode = Ind));
							Formal.Invariant(Formal.Implies((0 <= k) & (k < i), zeroAt[k] = ptrTab[k]));
							Formal.Decreases(nofptrs - i)
						END;
						x.offset := ptrTab[i]; GenMove(z, x); INC(i)
					END
				END
			ELSE
				AdjustStack(-size)
			END
	END AllocAndInitPtrs1;

END CodegenPtrInitFix.
