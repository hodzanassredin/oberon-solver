MODULE ConfSigMem ["libc.so.6"];
(** calloc для ConfSig.Big: буфер тела находки CryptoSigState.Seal вне кучи BlackBox (NEW такого размера даёт NIL). *)

	IMPORT S := SYSTEM;

	PROCEDURE [ccall] calloc* (n, size: LONGINT): S.ADRINT;
	PROCEDURE [ccall] free* (p: S.ADRINT);

END ConfSigMem.
