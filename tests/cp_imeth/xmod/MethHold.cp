MODULE MethHold;
(* Поле типа другого модуля: клиент MethHoldClient не импортирует MethLib, но вызывает h.c.Inc (L.Counter_Inc
	из заглушки-зависимости MethLib.def). *)

	IMPORT L := MethLib;

	TYPE Holder* = POINTER TO RECORD c-: L.Counter END;

END MethHold.
