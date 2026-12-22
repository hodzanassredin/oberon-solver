MODULE ObvRoles;
(** Роли ASSERT (roles.py), часть для парсера: виды ролей и проверка тега
	ASSERT(c) (*@ tag *). Источник ролей Oberon-07 (RoleSource) — M3. *)

	IMPORT ObvStr, ObvErrors;

	CONST
		precondition* = 0; postcondition* = 1; loopInvariant* = 2; loopVariant* = 3;
		typeInvariant* = 4; moduleInvariant* = 5; check* = 6;
		allowedTags = "loop invariant, check, requires [#n], ensures [#n]";

	PROCEDURE Prefix (IN s, p: ARRAY OF CHAR): BOOLEAN;
		VAR i: INTEGER;
	BEGIN
		i := 0; WHILE (p[i] # 0X) & (s[i] = p[i]) DO INC(i) END;
		RETURN p[i] = 0X
	END Prefix;

	PROCEDURE NormalizeTag* (IN text: ARRAY OF CHAR; line, col: INTEGER; OUT tag: ObvStr.Str; OUT err: ObvErrors.Error);
	(** normalize_tag: пробелы схлопываются, регистр нижний; затем
		^(loop invariant|check|requires|ensures)(\s*#\s*\d+)?$ *)
		VAR b: ObvStr.Builder; t: ObvStr.Str; i, n, k, from, to: INTEGER; head: ARRAY 16 OF CHAR; ok: BOOLEAN;
			digits: ObvStr.Builder;
	BEGIN
		tag := NIL; err := NIL;
		b := ObvStr.NewBuilder(); i := 0;
		WHILE text[i] # 0X DO
			WHILE ObvStr.IsSpace(text[i]) DO INC(i) END;
			IF text[i] # 0X THEN
				IF b.len > 0 THEN b.Char(" ") END;
				WHILE (text[i] # 0X) & ~ObvStr.IsSpace(text[i]) DO b.Char(ObvStr.Lower(text[i])); INC(i) END
			END
		END;
		t := b.Done(); n := ObvStr.Len(t^);
		IF Prefix(t^, "loop invariant") THEN head := "loop invariant"
		ELSIF Prefix(t^, "check") THEN head := "check"
		ELSIF Prefix(t^, "requires") THEN head := "requires"
		ELSIF Prefix(t^, "ensures") THEN head := "ensures"
		ELSE head := ""
		END;
		k := ObvStr.Len(head); ok := k > 0; digits := ObvStr.NewBuilder();
		IF ok & (k < n) THEN
			(* (\s*#\s*\d+) до конца *)
			i := k; IF t[i] = " " THEN INC(i) END;
			IF t[i] = "#" THEN
				INC(i); IF t[i] = " " THEN INC(i) END;
				from := i; WHILE (t[i] >= "0") & (t[i] <= "9") DO digits.Char(t[i]); INC(i) END;
				ok := (i > from) & (i = n)
			ELSE ok := FALSE
			END
		END;
		IF ~ok THEN
			(* text.strip() *)
			from := 0; WHILE ObvStr.IsSpace(text[from]) DO INC(from) END;
			to := ObvStr.Len(text); WHILE (to > from) & ObvStr.IsSpace(text[to - 1]) DO DEC(to) END;
			b := ObvStr.NewBuilder();
			b.Add("unknown ASSERT role tag (*@ "); b.AddStr(ObvStr.Sub(text, from, to - from));
			b.Add(" *); allowed tags: "); b.Add(allowedTags);
			err := ObvErrors.New(ObvErrors.parse, b.Done(), line, col);
			RETURN
		END;
		IF (head = "loop invariant") OR (head = "check") THEN
			IF digits.len > 0 THEN
				b := ObvStr.NewBuilder(); b.Add("tag '"); b.Add(head); b.Add("' takes no number");
				err := ObvErrors.New(ObvErrors.parse, b.Done(), line, col);
				RETURN
			END;
			tag := ObvStr.New(head)
		ELSIF digits.len > 0 THEN
			b := ObvStr.NewBuilder(); b.Add(head); b.Add(" #"); b.AddStr(digits.Done()); tag := b.Done()
		ELSE tag := ObvStr.New(head)
		END
	END NormalizeTag;

	PROCEDURE TagRole* (IN tag: ARRAY OF CHAR): INTEGER;
	BEGIN
		IF Prefix(tag, "loop invariant") THEN RETURN loopInvariant
		ELSIF Prefix(tag, "check") THEN RETURN check
		ELSIF Prefix(tag, "requires") THEN RETURN precondition
		ELSE ASSERT(Prefix(tag, "ensures"), 20); RETURN postcondition
		END
	END TagRole;

END ObvRoles.
