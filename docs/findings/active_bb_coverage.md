# Покрытие active_bb модулями (диалект CP)

Сгенерировано прогоном от 2026-12-22; см. `active_bb.md`. Числа: proved / failed / unknown режима безопасности; SKIPPED — число пропущенных процедур.

| модуль | статус | безопасность: proved / failed / unknown или причина | SKIPPED | время | GUI |
|---|---|---|---|---|---|
| Actor_dev/Mod64/VGui.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/Atomic.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/Dense.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Actor_dev/Mod/DenseStress.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor_dev/Mod/DenseUnloadCode.cp | проверен | 0 / 1 / 0 | 1 | 0s |  |
| Actor_dev/Mod/DenseUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/Flow.cp | заблокирован | процедура импорта `ActorV.SpawnWith` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/GdbProbe.cp | проверен | 10 / 9 / 27 | 1 | 7s |  |
| Actor_dev/Mod/GrainUnloadCode.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Actor_dev/Mod/GrainUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/LayoutProbe.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Actor_dev/Mod/Rx.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Actor_dev/Mod/Seq.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Actor_dev/Mod/SwapArr1.cp | заблокирован | тип импорта `M.Op` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/SwapArr2.cp | заблокирован | тип импорта `M.Op` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/SwapArr3.cp | заблокирован | тип импорта `M.Op` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/Swap.cp | заблокирован | тип импорта `M.Inc` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/SwapGrid1.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Actor_dev/Mod/SwapGrid2.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Actor_dev/Mod/SwapHold.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Actor_dev/Mod/SwapK1.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Actor_dev/Mod/SwapK2.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Actor_dev/Mod/SwapMsg.cp | проверен | 0 / 2 / 2 | 0 | 0s |  |
| Actor_dev/Mod/SwapRx1.cp | заблокирован | тип импорта `M.Inc` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/SwapRx2.cp | заблокирован | тип импорта `M.Inc` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/SwapRx3.cp | заблокирован | тип импорта `M.Inc` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/SwapSameB.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Actor_dev/Mod/SwapSame.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Actor_dev/Mod/SwapSameUse.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Actor_dev/Mod/SwapSeq1.cp | проверен | 7 / 5 / 0 | 1 | 6s |  |
| Actor_dev/Mod/SwapSeq2.cp | проверен | 7 / 5 / 0 | 1 | 6s |  |
| Actor_dev/Mod/SwapV1.cp | заблокирован | процедура импорта `M.Held` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/SwapV2.cp | заблокирован | процедура импорта `M.Held` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/ThreadsLibc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/ThreadsProbe.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Actor_dev/Mod/VAnts.cp | тайм-аут | — |  | > 600 s |  |
| Actor_dev/Mod/VAntsNet.cp | тайм-аут | — |  | > 600 s |  |
| Actor_dev/Mod/VAntsStress.cp | заблокирован | процедура импорта `Stress.Now` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/VAntsTest.cp | заблокирован | тип импорта `A.Go` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/V.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Actor_dev/Mod/VDebug.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  | GUI |
| Actor_dev/Mod/VDebugGui.cp | проверен | 2 / 2 / 4 | 1 | 2s | GUI |
| Actor_dev/Mod/VGrain.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Actor_dev/Mod/VGrainLog.cp | заблокирован | тип импорта `Core.Entries` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/VGrainPar.cp | заблокирован | процедура импорта `Stress.Now` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/VGrainStress.cp | заблокирован | процедура импорта `Stress.Rand` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/VJournal.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor_dev/Mod/VNet.cp | заблокирован | undefined procedure 'SIZE' |  |  |  |
| Actor_dev/Mod/VNetTcp.cp | проверен | 60 / 4 / 37 | 0 | 55s |  |
| Actor_dev/Mod/VNode.cp | проверен | 14 / 2 / 1 | 9 | 6s |  |
| Actor_dev/Mod/VOs.cp | проверен | 27 / 14 / 28 | 0 | 9s |  |
| Actor_dev/Mod/VPar.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor_dev/Mod/VPersist.cp | заблокирован | процедура импорта `ActorV.SpawnWith` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/VProfBench.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor_dev/Mod/VProfBenchOn.cp | проверен | 0 / 0 / 1 | 1 | 0s |  |
| Actor_dev/Mod/VProfBenchSamp.cp | заблокирован | процедура импорта `DevProfiler__Lin.Threads` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/VProf.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor_dev/Mod/VRemind.cp | тайм-аут | — |  | > 600 s |  |
| Actor_dev/Mod/VRemindStress.cp | заблокирован | процедура импорта `Sys.usleep` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/VSim.cp | проверен | 32 / 4 / 7 | 43 | 7s |  |
| Actor_dev/Mod/VSimNet.cp | проверен | 7 / 2 / 4 | 10 | 3s |  |
| Actor_dev/Mod/VStream.cp | проверен | 28 / 11 / 14 | 18 | 13s |  |
| Actor_dev/Mod/VStress.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor_dev/Mod/VStressUtil.cp | проверен | 10 / 7 / 10 | 0 | 4s |  |
| Actor_dev/Mod/VSup.cp | заблокирован | процедура импорта `ActorV.SpawnWith` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/VTask.cp | проверен | 85 / 1 / 55 | 5 | 70s |  |
| Actor_dev/Mod/VTls.cp | заблокирован | тип импорта `SH.Bytes` не выражен в заглушке |  |  |  |
| Actor_dev/Mod/VTlsData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Actor_dev/Mod/VWindow.cp | проверен | 68 / 17 / 15 | 12 | 16s |  |
| Actor_dev/Mod/VWorkers.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor_dev/Mod/ZeroProbe.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Actor/ModActive/Dense.cp | заблокирован | процедура импорта `Kernel.TypeOf` отброшена в заглушке (тип параметра) |  |  |  |
| Actor/ModActive/FileJournal.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor/ModActive/Flow.cp | проверен | 38 / 9 / 15 | 4 | 3s |  |
| Actor/ModActive/Journal.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor/ModActive/KvJournal.cp | заблокирован | разбор: expected ')', found '.' ('.') |  |  |  |
| Actor/ModActive/Rx.cp | заблокирован | процедура импорта `Kernel.TypeOf` отброшена в заглушке (тип параметра) |  |  |  |
| Actor/ModActive/Seq.cp | заблокирован | процедура импорта `Kernel.TypeOf` отброшена в заглушке (тип параметра) |  |  |  |
| Actor/ModActive/V.cp | заблокирован | разбор: expected ';', found 'INT' (89) |  |  |  |
| Actor/ModActive/VDebug.cp | заблокирован | разбор: expected ';', found 'INT' (89) |  |  |  |
| Actor/ModActive/VDebugView.cp | тайм-аут | — |  | > 600 s | GUI |
| Actor/ModActive/VGrain.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Actor/ModActive/VHash.cp | проверен | 16 / 6 / 10 | 0 | 34s |  |
| Actor/ModActive/VJournal.cp | заблокирован | undefined procedure 'SIZE' |  |  |  |
| Actor/ModActive/VNet.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Actor/ModActive/VNetTcp.cp | проверен | 94 / 15 / 30 | 9 | 52s |  |
| Actor/ModActive/VOs.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VOs__Lin.cp | заблокирован | процедура импорта `LinKernel.SetWorkerTrap` отброшена в заглушке (тип параметра) |  |  |  |
| Actor/ModActive/VOs__Win.cp | заблокирован | разбор: expected ';', found 'INT' (72) |  |  |  |
| Actor/ModActive/VPersist.cp | заблокирован | arrays of this element type are not supported |  |  |  |
| Actor/ModActive/VRemind.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Actor/ModActive/VSec.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VSim.cp | заблокирован | arrays of this element type are not supported |  |  |  |
| Actor/ModActive/VSimNet.cp | заблокирован | unknown identifier 'VN' in requires of Name |  |  |  |
| Actor/ModActive/VStream.cp | заблокирован | процедура импорта `Kernel.TypeOf` отброшена в заглушке (тип параметра) |  |  |  |
| Actor/ModActive/VTask.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor/ModActive/VTls.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Actor/ModActive/VWindow.cp | проверен | 50 / 32 / 10 | 1 | 191s |  |
| Aitools/Mod/ExportBlackBox.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  | GUI |
| Aitools/Mod/ImportCp.cp | проверен | 20 / 1 / 2 | 1 | 26s | GUI |
| Async_dev/Mod64Active/WinWorkers.cp | проверен | 7 / 0 / 17 | 3 | 84s |  |
| Async_dev/Mod64/Bench.cp | заблокирован | процедура импорта `System_devClock.now` отброшена в заглушке (тип параметра) |  |  |  |
| Async_dev/Mod64/Computons.cp | проверен | 114 / 4 / 53 | 3 | 61s |  |
| Async_dev/Mod64/Mpi.cp | проверен | 27 / 1 / 13 | 0 | 9s |  |
| Async_dev/Mod64/Stacks.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  |  |
| Async_dev/Mod64/Workers.cp | проверен | 7 / 0 / 17 | 3 | 87s |  |
| Async_dev/Mod/Channels.cp | проверен | 218 / 20 / 103 | 0 | 60s |  |
| Async_dev/Mod/CtxChan.cp | проверен | 320 / 10 / 102 | 0 | 82s |  |
| Async_dev/Mod/CtxSleep.cp | проверен | 72 / 5 / 19 | 0 | 6s |  |
| Async_dev/Mod/Events.cp | заблокирован | unknown type 'NodeBuilder' |  |  |  |
| Async_dev/Mod/IO.cp | проверен | 138 / 3 / 93 | 0 | 271s |  |
| Async_dev/Mod/Poller.cp | тайм-аут | — |  | > 600 s |  |
| Async_dev/Mod/Protocol.cp | заблокирован | процедура импорта `UnitAssert.NotNil` отброшена в заглушке (тип параметра) |  |  |  |
| Async_dev/Mod/Stm.cp | заблокирован | procedure 'PointVar_Set' expects 3 argument(s), got 2 |  |  |  |
| Async/Mod64Active/Computon.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Async/Mod64Active/Mpi.cp | проверен | 16 / 9 / 1 | 10 | 78s |  |
| Async/Mod64Active/Work.cp | проверен | 5 / 0 / 1 | 5 | 0s |  |
| Async/Mod64Active/WorkLin.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Async/Mod64/WinSock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Async/ModActive/Chan.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Async/ModActive/Event.cp | заблокирован | unknown type 'Token' |  |  |  |
| Async/ModActive/IO.cp | проверен | 13 / 2 / 10 | 0 | 16s |  |
| Async/ModActive/Once.cp | проверен | 102 / 3 / 0 | 0 | 2s |  |
| Async/ModActive/Proto.cp | тайм-аут | — |  | > 600 s |  |
| Async/ModActive/Select.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Async/ModActive/Stm.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Cas_dev/Mod/Bench.cp | проверен | 7 / 0 / 2 | 5 | 4s |  |
| Cas_dev/Mod/Change.cp | проверен | 28 / 6 / 46 | 0 | 4s |  |
| Cas_dev/Mod/Chunk.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Cas_dev/Mod/Hash.cp | заблокирован | процедура импорта `CasHash.ToHex` отброшена в заглушке (тип параметра) |  |  |  |
| Cas_dev/Mod/Store.cp | заблокирован | процедура импорта `CasHash.ToHex` отброшена в заглушке (тип параметра) |  |  |  |
| Cas_dev/Mod/Tree.cp | проверен | 26 / 5 / 19 | 9 | 30s |  |
| Cas/Mod/Change.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Cas/Mod/Chunk.cp | проверен | 30 / 3 / 2 | 0 | 6s |  |
| Cas/Mod/Files.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Cas/Mod/Hash.cp | тайм-аут | — |  | > 600 s |  |
| Cas/Mod/Store.cp | проверен | 68 / 2 / 20 | 0 | 4s |  |
| Cas/Mod/Tree.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Check_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod64/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Callback64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Callback64.cp | проверен | 0 / 2 / 1 | 2 | 0s |  |
| Check/Mod/Callback64Native.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Callback64Probe.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/CCallAlias.cp | проверен | 2 / 0 / 22 | 0 | 1s |  |
| Check/Mod/Charts.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Check/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Check/Mod/CodeDataGap.cp | проверен | 12 / 0 / 4 | 0 | 0s |  |
| Check/Mod/Combo.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/Compiler64.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Check/Mod/DialogGet.cp | проверен | 0 / 1 / 0 | 5 | 1s |  |
| Check/Mod/Elf64.cp | проверен | 0 / 2 / 0 | 1 | 1s |  |
| Check/Mod/Elf64State.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Files64.cp | проверен | 7 / 1 / 2 | 0 | 1s |  |
| Check/Mod/HeapSpyAuto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/HeapSpy.cp | проверен | 16 / 0 / 0 | 1 | 4s | GUI |
| Check/Mod/HrKernel32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/HrTest.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/HrUser32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/InsistentActions.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Kernel2.cp | заблокирован | unknown type 'Item1' |  |  |  |
| Check/Mod/Librarian.cp | проверен | 4 / 1 / 2 | 0 | 1s | GUI |
| Check/Mod/LinDrag64.cp | заблокирован | field StdWindows.Window^.backend has an unsupported type: unknown type 'WindowBackend' |  |  | GUI |
| Check/Mod/LinDragAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk3Auto.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinGtk3.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/LinGtk4Auto.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinGtk4.cp | заблокирован | тип импорта `C.cairo_surface_t` не выражен в заглушке |  |  | GUI |
| Check/Mod/LinGtk4Manual.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinGui64.cp | заблокирован | field StdWindows.Window^.backend has an unsupported type: unknown type 'WindowBackend' |  |  | GUI |
| Check/Mod/LinGuiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinHeap64.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Check/Mod/LinMath64.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinPrintingAuto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinPrinting.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Check/Mod/LinScrollAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinScroll.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Check/Mod/LinSignalApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinSignals.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Check/Mod/LinTextDragAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinTextDrag.cp | заблокирован | field StdWindows.Window^.backend has an unsupported type: unknown type 'WindowBackend' |  |  | GUI |
| Check/Mod/LoaderBroken.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Check/Mod/LoaderDep.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Check/Mod/LoaderLegacy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LoaderPlugin.cp | заблокирован | процедура импорта `N.RtlLookupFunctionEntry` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/LoaderState.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Log.cp | проверен | 108 / 15 / 39 | 0 | 220s |  |
| Check/Mod/Loop.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Check/Mod/Math64.cp | проверен | 0 / 2 / 0 | 19 | 0s |  |
| Check/Mod/MaxMemory.cp | проверен | 13 / 0 / 1 | 0 | 1s |  |
| Check/Mod/MdiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/MdiColorAuto32.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/MdiFramework64.cp | заблокирован | процедура импорта `A.IsWindowVisible` отброшена в заглушке (тип параметра) |  |  | GUI |
| Check/Mod/Multiline.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Pe64Dep.cp | проверен | 0 / 2 / 0 | 0 | 27s |  |
| Check/Mod/Pe64Main.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64MainGui.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64User32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResourceApi64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResources32.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/PeResources64.cp | заблокирован | заглушка `CheckPeResourceApi64` не разбирается: unexpected token '[' in module declarations (line 9) |  |  |  |
| Check/Mod/Position.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Check/Mod/RastersPng.cp | проверен | 3 / 1 / 1 | 2 | 0s | GUI |
| Check/Mod/RealFormat64.cp | проверен | 0 / 1 / 2 | 1 | 0s |  |
| Check/Mod/SandBox.cp | заблокирован | anonymous fixed-size array type in a parameter list is not Oberon-07 (FormalType = {ARRAY OF} qualident); declare a named type, e.g. TYPE Vec = ARRAY 4 OF INTEGER, and use it for the parameter |  |  |  |
| Check/Mod/Selectors.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/SymLinks.cp | проверен | 12 / 2 / 4 | 0 | 2s |  |
| Check/Mod/TestHr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/TimedExecute.cp | проверен | 0 / 0 / 3 | 0 | 1s |  |
| Check/Mod/Wheeler.cp | проверен | 336 / 2 / 4 | 0 | 12s | GUI |
| Check/Mod/WinApi64.cp | заблокирован | тип импорта `A.HWND` не выражен в заглушке |  |  |  |
| Check/Mod/WinBitmapLayout64.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Check/Mod/WinCFrames64.cp | заблокирован | тип импорта `A.HWND` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinCFramesLayout64.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Check/Mod/WinClipboard64.cp | заблокирован | field StdWindows.Window^.backend has an unsupported type: unknown type 'WindowBackend' |  |  | GUI |
| Check/Mod/WinClipboardConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinColor32.cp | заблокирован | тип импорта `A.HWND` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinColor64.cp | заблокирован | тип импорта `A.HWND` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinCtlLayout64.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Check/Mod/WindowsTitles.cp | проверен | 1 / 1 / 2 | 0 | 0s | GUI |
| Check/Mod/WinDrag64.cp | заблокирован | тип импорта `A.POINT` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinDragConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinDragProbe64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/WinExternal64.cp | проверен | 0 / 0 / 1 | 3 | 1s | GUI |
| Check/Mod/WinExternalConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinFiles64.cp | заблокирован | процедура импорта `A.GetTempPathW` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinFilesLong64.cp | заблокирован | процедура импорта `A.GetTempPathW` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinFramework64.cp | заблокирован | undefined procedure 'SIZE' |  |  | GUI |
| Check/Mod/WinFrameworkAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinGui64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinGuiConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinHeap64.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  | GUI |
| Check/Mod/WinHeapConfig64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinKernel64.cp | проверен | 0 / 3 / 0 | 1 | 0s |  |
| Check/Mod/WinKernel64Recovery.cp | проверен | 0 / 4 / 1 | 2 | 1s |  |
| Check/Mod/WinKernel64Recursive.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Check/Mod/WinLoader64.cp | заблокирован | процедура импорта `N.RtlLookupFunctionEntry` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinMath64.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/WinMMLayout64.cp | заблокирован | заглушка `WinMM` не разбирается: unexpected token '[' in module declarations (line 1112) |  |  |  |
| Check/Mod/WinNetLayout64.cp | заблокирован | заглушка `WinNet` не разбирается: unexpected token '[' in module declarations (line 735) |  |  |  |
| Check/Mod/WinPrinting64.cp | заблокирован | тип импорта `A.DOCINFOW` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinProfiler64.cp | заблокирован | тип импорта `A.CONTEXT` не выражен в заглушке |  |  |  |
| Check/Mod/WinProfilerAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinRealFormat64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinStartup64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinSubsystem64.cp | заблокирован | заглушка `WinRpc` не разбирается: unexpected token '[' in module declarations (line 390) |  |  |  |
| Check/Mod/WinV24Layout64.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Comm_dev/Mod64/Resolver.cp | проверен | 3 / 0 / 9 | 1 | 2s |  |
| Comm_dev/Mod/Fixes.cp | проверен | 19 / 0 / 13 | 0 | 21s |  |
| Comm_dev/Mod/FixesLin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Comm/Mod/ObxStreamsClient.cp | заблокирован | разбор: unexpected token 'IDENT' in module declarations |  |  | GUI |
| Comm/Mod/ObxStreamsServer.cp | заблокирован | разбор: unexpected token 'IDENT' in module declarations |  |  | GUI |
| Comm/Mod/Streams.cp | проверен | 0 / 2 / 2 | 0 | 22s |  |
| Comm/Mod/TCP.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Comm/Mod/TCP__Fbsd.cp | заблокирован | тип импорта `Net.fd_set` не выражен в заглушке |  |  |  |
| Comm/Mod/TCP__Lin.cp | заблокирован | тип импорта `Net.fd_set` не выражен в заглушке |  |  |  |
| Comm/Mod/TCP__Nbsd.cp | заблокирован | тип импорта `Net.fd_set` не выражен в заглушке |  |  |  |
| Comm/Mod/TCP__Obsd.cp | заблокирован | тип импорта `Net.fd_set` не выражен в заглушке |  |  |  |
| Comm/Mod/TCP__Win.cp | заблокирован | заглушка `WinNet` не разбирается: unexpected token '[' in module declarations (line 735) |  |  |  |
| Comm/Mod/V24.cp | проверен | 0 / 10 / 0 | 5 | 2s |  |
| Comm/Mod/V24__Fbsd.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Lin.cp | проверен | 54 / 19 / 17 | 1 | 4s |  |
| Comm/Mod/V24__Nbsd.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Obsd.cp | проверен | 54 / 19 / 17 | 1 | 3s |  |
| Comm/Mod/V24__Win.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Com/Mod/Aggregate.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/Connect.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/Debug.cp | заблокирован | тип импорта `COM.GUID` не выражен в заглушке |  |  | GUI |
| Com/Mod/Enum.cp | заблокирован | тип импорта `WinOle.IEnumUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/EnumRect.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/InterfaceGen.cp | заблокирован | заглушка `ComTypeLibs` не разбирается: anonymous fixed-size array type in a parameter list is not Oberon-07 (FormalType = {ARRAY OF} qualident); declare a named type, e.g. TYPE Vec = ARRAY 4 OF INTEGER, and use it for the parameter (line 27) |  |  | GUI |
| Com/Mod/Koala.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/KoalaDll.cp | заблокирован | разбор: unexpected character '\\' |  |  |  |
| Com/Mod/KoalaExe.cp | заблокирован | разбор: unexpected character '\\' |  |  |  |
| Com/Mod/KoalaTst.cp | заблокирован | тип импорта `WinOle.IClassFactory` не выражен в заглушке |  |  |  |
| Com/Mod/Object.cp | заблокирован | разбор: unexpected character '\\' |  |  |  |
| Com/Mod/PhoneBookActiveX.cp | заблокирован | разбор: unexpected character '\\' |  |  |  |
| Com/Mod/PhoneBookClient.cp | заблокирован | тип импорта `ComPhoneBook.ILookup` не выражен в заглушке |  |  |  |
| Com/Mod/PhoneBook.cp | заблокирован | anonymous fixed-size array type in a parameter list is not Oberon-07 (FormalType = {ARRAY OF} qualident); declare a named type, e.g. TYPE Vec = ARRAY 4 OF INTEGER, and use it for the parameter |  |  |  |
| Com/Mod/Tools.cp | заблокирован | тип импорта `WinApi.PtrWSTR` не выражен в заглушке |  |  |  |
| Com/Mod/TypeLibs.cp | заблокирован | anonymous fixed-size array type in a parameter list is not Oberon-07 (FormalType = {ARRAY OF} qualident); declare a named type, e.g. TYPE Vec = ARRAY 4 OF INTEGER, and use it for the parameter |  |  | GUI |
| Cons/Mod/Compiler.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Cons/Mod/Fonts.cp | проверен | 4 / 2 / 2 | 0 | 11s | GUI |
| Cons/Mod/Interp.cp | проверен | 1 / 2 / 6 | 4 | 14s | GUI |
| Cons/Mod/Log.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Cons/Mod/Windows.cp | проверен | 14 / 35 / 2 | 1 | 15s | GUI |
| Crypto_dev/Mod/Arch.cp | проверен | 58 / 3 / 1 | 4 | 105s |  |
| Crypto_dev/Mod/BigNumbers.cp | заблокирован | тип импорта `Streams.StringWriter` не выражен в заглушке |  |  |  |
| Crypto_dev/Mod/ChaCha20.cp | проверен | 31 / 4 / 13 | 3 | 2s |  |
| Crypto_dev/Mod/Ciphers.cp | заблокирован | процедура импорта `CryptoCiphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/Cnsa.cp | заблокирован | процедура импорта `CryptoCiphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/DH.cp | проверен | 24 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/EC.cp | проверен | 101 / 4 / 61 | 1 | 13s |  |
| Crypto_dev/Mod/ECDSA.cp | проверен | 72 / 5 / 70 | 2 | 10s |  |
| Crypto_dev/Mod/Ed25519.cp | проверен | 7 / 4 / 10 | 2 | 1s |  |
| Crypto_dev/Mod/Gcm.cp | заблокирован | процедура импорта `CryptoCiphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/Hashes.cp | проверен | 103 / 3 / 46 | 0 | 5s |  |
| Crypto_dev/Mod/HeapHist.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Crypto_dev/Mod/HKDF.cp | проверен | 6 / 2 / 1 | 4 | 1s |  |
| Crypto_dev/Mod/HMAC.cp | проверен | 108 / 4 / 10 | 2 | 7s |  |
| Crypto_dev/Mod/Hosts.cp | проверен | 48 / 33 / 5 | 1 | 47s |  |
| Crypto_dev/Mod/LMS.cp | заблокирован | процедура импорта `UnitAssert.NotNil` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/LMSData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/MLDSACerts.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/MLDSA.cp | тайм-аут | — |  | > 600 s |  |
| Crypto_dev/Mod/MLDSAData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/MLKEM.cp | тайм-аут | — |  | > 600 s |  |
| Crypto_dev/Mod/MLKEMData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/O35.cp | заблокирован | тип импорта `H.Bytes` не выражен в заглушке |  |  |  |
| Crypto_dev/Mod/O35Data.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/OcspAia.cp | проверен | 16 / 8 / 16 | 9 | 191s |  |
| Crypto_dev/Mod/OcspAiaData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/Ocsp.cp | проверен | 7 / 2 / 9 | 16 | 443s |  |
| Crypto_dev/Mod/OcspData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/OsRandom.cp | проверен | 26 / 2 / 3 | 0 | 31s |  |
| Crypto_dev/Mod/PKCS1.cp | заблокирован | процедура импорта `Primes.NewPrime` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/PKCS8.cp | проверен | 26 / 9 / 8 | 19 | 5s |  |
| Crypto_dev/Mod/PKCS8Data.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/PRF.cp | проверен | 28 / 2 / 2 | 1 | 2s |  |
| Crypto_dev/Mod/PSS.cp | заблокирован | процедура импорта `CryptoRSA.PubKey` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/RSA.cp | заблокирован | процедура импорта `CryptoPrimes.NewPrime` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/SHA512.cp | проверен | 69 / 3 / 12 | 2 | 30s |  |
| Crypto_dev/Mod/SlhCerts.cp | тайм-аут | — |  | > 600 s |  |
| Crypto_dev/Mod/SLHDSA.cp | проверен | 50 / 9 / 15 | 22 | 122s |  |
| Crypto_dev/Mod/SLHDSAData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/Timing.cp | проверен | 29 / 1 / 9 | 0 | 13s |  |
| Crypto_dev/Mod/TLS13.cp | проверен | 23 / 2 / 2 | 9 | 1s |  |
| Crypto_dev/Mod/TLS13Data.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/TLS.cp | проверен | 33 / 2 / 7 | 0 | 30s |  |
| Crypto_dev/Mod/TlsMem.cp | тайм-аут | — |  | > 600 s |  |
| Crypto_dev/Mod/TlsMlDsa.cp | тайм-аут | — |  | > 600 s |  |
| Crypto_dev/Mod/TlsMlDsaData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/TlsPush.cp | тайм-аут | — |  | > 600 s |  |
| Crypto_dev/Mod/TlsResume.cp | тайм-аут | — |  | > 600 s |  |
| Crypto_dev/Mod/TLSServer.cp | проверен | 2 / 0 / 2 | 1 | 14s |  |
| Crypto_dev/Mod/TlsSlh.cp | заблокирован | тип импорта `H.Bytes` не выражен в заглушке |  |  |  |
| Crypto_dev/Mod/TLSWeb.cp | проверен | 33 / 4 / 10 | 3 | 65s |  |
| Crypto_dev/Mod/X25519.cp | проверен | 65 / 3 / 5 | 0 | 22s |  |
| Crypto_dev/Mod/X509.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/X509Data.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/X509Modern.cp | проверен | 0 / 0 / 0 | 5 | 0s |  |
| Crypto_dev/Mod/X509ModernData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/X509Slh.cp | заблокирован | тип импорта `H.Bytes` не выражен в заглушке |  |  |  |
| Crypto_dev/Mod/X509SlhData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto_dev/Mod/XMSS.cp | проверен | 270 / 29 / 55 | 10 | 36s |  |
| Crypto_dev/Mod/XMSSData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Crypto/Mod64/Arch.cp | проверен | 0 / 1 / 0 | 2 | 1s |  |
| Crypto/Mod/AES.cp | заблокирован | unknown constant 'Ciphers.ECB' |  |  |  |
| Crypto/Mod/AesNi.cp | заблокирован | разбор: expected ';', found 'INT' (83) |  |  |  |
| Crypto/Mod/AosBigNumbers.cp | заблокирован | процедура импорта `AO.TOUNSIGNED32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/AosBIT.cp | заблокирован | тип импорта `AO.FLOAT64` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosClock.cp | проверен | 26 / 1 / 12 | 0 | 2s |  |
| Crypto/Mod/AosCommStreams.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Crypto/Mod/AosCompat.cp | заблокирован | type 'ADDRESS' shadows a predeclared identifier |  |  |  |
| Crypto/Mod/AosDates.cp | тайм-аут | — |  | > 600 s |  |
| Crypto/Mod/AosFileStreams.cp | заблокирован | тип импорта `Streams.Position` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosIP.cp | проверен | 86 / 0 / 30 | 3 | 56s |  |
| Crypto/Mod/AosPipes.cp | заблокирован | unknown type 'PipeSender' |  |  |  |
| Crypto/Mod/AosRandom.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Crypto/Mod/AosRealConversions.cp | заблокирован | тип импорта `AO.FLOAT64` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosStreams.cp | заблокирован | тип импорта `AO.SET64` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosStrings.cp | заблокирован | тип импорта `AO.FLOAT64` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosTCP.cp | заблокирован | тип импорта `Streams.Connection` не выражен в заглушке |  |  |  |
| Crypto/Mod/ARC4.cp | проверен | 51 / 16 / 2 | 1 | 8s |  |
| Crypto/Mod/Arch.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Crypto/Mod/ASN1.cp | проверен | 111 / 7 / 10 | 1 | 7s |  |
| Crypto/Mod/Base64.cp | проверен | 138 / 26 / 44 | 0 | 14s |  |
| Crypto/Mod/Blowfish.cp | проверен | 359 / 6 / 0 | 7 | 96s |  |
| Crypto/Mod/CAST.cp | тайм-аут | — |  | > 600 s |  |
| Crypto/Mod/ChaCha20.cp | заблокирован | процедура импорта `AO.UAdd32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/Ciphers.cp | заблокирован | процедура импорта `AO.COPY` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/Cnsa.cp | проверен | 64 / 7 / 18 | 1 | 167s |  |
| Crypto/Mod/DES3.cp | проверен | 2 / 0 / 0 | 6 | 0s |  |
| Crypto/Mod/DES.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Crypto/Mod/DiffieHellman.cp | проверен | 14 / 2 / 0 | 2 | 18s |  |
| Crypto/Mod/EC.cp | заблокирован | процедура импорта `AO.LONG32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/ECDSA.cp | проверен | 85 / 9 / 5 | 0 | 28s |  |
| Crypto/Mod/Ed25519.cp | заблокирован | процедура импорта `AO.ULSH32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/FieldElement.cp | заблокирован | процедура импорта `AO.UBitwiseAnd64` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/Fortuna.cp | заблокирован | процедура импорта `AO.TOUNSIGNED32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/FortunaRng.cp | заблокирован | unknown type 'EntropyCollector' |  |  |  |
| Crypto/Mod/Gcm.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Crypto/Mod/Hashes.cp | заблокирован | процедура импорта `AO.COPY` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/HKDF.cp | проверен | 37 / 0 / 17 | 0 | 25s |  |
| Crypto/Mod/HMAC.cp | заблокирован | procedure 'HMac_Initialize' expects 3 argument(s), got 1 |  |  |  |
| Crypto/Mod/IDEA.cp | тайм-аут | — |  | > 600 s |  |
| Crypto/Mod/KeccakF1600.cp | проверен | 240 / 4 / 8 | 6 | 258s |  |
| Crypto/Mod/KeccakSponge.cp | заблокирован | procedure 'Instance_Initialize' expects 3 argument(s), got 1 |  |  |  |
| Crypto/Mod/LMS.cp | тайм-аут | — |  | > 600 s |  |
| Crypto/Mod/MD5.cp | тайм-аут | — |  | > 600 s |  |
| Crypto/Mod/MLDSA.cp | тайм-аут | — |  | > 600 s |  |
| Crypto/Mod/MLKEM.cp | тайм-аут | — |  | > 600 s |  |
| Crypto/Mod/ModExp.cp | проверен | 5 / 2 / 2 | 4 | 23s |  |
| Crypto/Mod/MontAsm.cp | заблокирован | разбор: expected ';', found 'INT' (83) |  |  |  |
| Crypto/Mod/OcspFetch.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Crypto/Mod/OsRandom.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/OsRandom__Lin.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Crypto/Mod/OsRandom__Win.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Crypto/Mod/PKCS1.cp | заблокирован | процедура импорта `AO.LogHex` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/PKCS8.cp | заблокирован | процедура импорта `Ciphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/Primes.cp | заблокирован | процедура импорта `B.ModWord` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/PSS.cp | заблокирован | field CryptoRSA.Key^.modulus has an unsupported type: unknown type 'Number' |  |  |  |
| Crypto/Mod/RSA.cp | заблокирован | процедура импорта `AO.TOSIGNED32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/SHA1.cp | тайм-аут | — |  | > 375 s |  |
| Crypto/Mod/SHA256.cp | заблокирован | процедура импорта `AO.SHORTHIGH64Raw` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/SHA384.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/SHA3.cp | проверен | 6 / 3 / 1 | 3 | 0s |  |
| Crypto/Mod/SHA512.cp | заблокирован | процедура импорта `AO.ULSH64` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/Sha512Sse.cp | заблокирован | разбор: expected ';', found 'INT' (83) |  |  |  |
| Crypto/Mod/SigState.cp | проверен | 112 / 20 / 9 | 2 | 24s |  |
| Crypto/Mod/SLHDSA.cp | тайм-аут | — |  | > 600 s |  |
| Crypto/Mod/TCPServices.cp | заблокирован | unknown type 'Agent' |  |  |  |
| Crypto/Mod/TLS.cp | заблокирован | unknown type 'DoubleLong' |  |  |  |
| Crypto/Mod/TLSPush.cp | заблокирован | тип импорта `Streams.Receiver` не выражен в заглушке |  |  |  |
| Crypto/Mod/TLSStream.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Crypto/Mod/Utils.cp | заблокирован | процедура импорта `AO.LogHex` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/X25519.cp | проверен | 146 / 5 / 13 | 0 | 169s |  |
| Crypto/Mod/X509.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Crypto/Mod/XMSS.cp | тайм-аут | — |  | > 600 s |  |
| Ctl/Mod/Access9.cp | тайм-аут | — |  | > 180 s |  |
| Ctl/Mod/ADODB.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/C.cp | заблокирован | unknown constant 'WinOle.GUID_NULL' |  |  |  |
| Ctl/Mod/DAO36.cp | заблокирован | unknown type '_TableDef' |  |  |  |
| Ctl/Mod/Excel9.cp | тайм-аут | — |  | > 180 s |  |
| Ctl/Mod/Graph9.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/MSForms.cp | заблокирован | тип импорта `CtlT.IUnknown` не выражен в заглушке |  |  |  |
| Ctl/Mod/OfficeBinder.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/Office.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/Outlook9.cp | заблокирован | unknown type '_SyncObject' |  |  |  |
| Ctl/Mod/PowerPoint9.cp | заблокирован | unknown type '_Presentation' |  |  |  |
| Ctl/Mod/StdType.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/T.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Ctl/Mod/VBIDE.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/Word9.cp | тайм-аут | — |  | > 180 s |  |
| Demo_dev/Mod/Examples.cp | проверен | 6 / 0 / 3 | 0 | 2s |  |
| Demo_dev/Mod/Gui.cp | проверен | 91 / 7 / 12 | 0 | 7s |  |
| Demo/Mod64/ExternalVariable.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Demo/Mod64/FixCFloatWin.cp | проверен | 2 / 1 / 0 | 4 | 0s |  |
| Demo/Mod64/FixCFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/FixCFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/MD5.cp | тайм-аут | — |  | > 180 s | GUI |
| Demo/Mod64/Parameters.cp | проверен | 12 / 1 / 2 | 0 | 3s | GUI |
| Demo/ModActive/Ants.cp | тайм-аут | — |  | > 180 s | GUI |
| Demo/ModActive/Barber.cp | проверен | 141 / 7 / 6 | 0 | 3s |  |
| Demo/ModActive/Boring.cp | проверен | 23 / 1 / 7 | 0 | 3s |  |
| Demo/ModActive/Buffer.cp | проверен | 80 / 4 / 5 | 0 | 3s |  |
| Demo/ModActive/Group.cp | проверен | 24 / 5 / 7 | 0 | 2s |  |
| Demo/ModActive/ModuleMonitor.cp | проверен | 106 / 4 / 9 | 0 | 4s |  |
| Demo/ModActive/Philo.cp | проверен | 40 / 3 / 9 | 0 | 3s |  |
| Demo/ModActive/PingPong.cp | проверен | 17 / 2 / 7 | 0 | 5s |  |
| Demo/ModActive/Pipeline.cp | проверен | 52 / 4 / 14 | 0 | 14s |  |
| Demo/ModActive/ReaderWriter.cp | проверен | 58 / 7 / 13 | 0 | 5s |  |
| Demo/ModActive/SelectTimeout.cp | проверен | 25 / 0 / 3 | 0 | 1s |  |
| Demo/ModActive/Sieve.cp | проверен | 20 / 2 / 8 | 0 | 3s |  |
| Demo/ModActive/Support.cp | проверен | 0 / 0 / 3 | 0 | 1s |  |
| Demo/ModActive/WorkerPool.cp | проверен | 37 / 2 / 8 | 0 | 7s |  |
| Dev_dev/Mod64/CFloatWin.cp | заблокирован | процедура импорта `U.sqrtf` отброшена в заглушке (тип параметра) |  |  |  |
| Dev_dev/Mod64/CFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Mod64/CFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Mod/CCallVar.cp | заблокирован | arrays of this element type are not supported |  |  |  |
| Dev_dev/Mod/CFloat.cp | проверен | 0 / 0 / 0 | 8 | 0s |  |
| Dev_dev/Mod/Odc.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  | GUI |
| Dev_dev/Mod/OdcStdTest.cp | заблокирован | процедура импорта `UnitAssert.NotNil` отброшена в заглушке (тип параметра) |  |  | GUI |
| Dev_dev/Mod/OdcTest.cp | заблокирован | процедура импорта `UnitAssert.NotNil` отброшена в заглушке (тип параметра) |  |  | GUI |
| Dev_dev/Mod/OpenArr.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  |  |
| Dev_dev/Mod/ProfLinBench.cp | тайм-аут | — |  | > 180 s |  |
| Dev_dev/Mod/ProfLin.cp | заблокирован | процедура импорта `DevProfiler__Lin.Threads` отброшена в заглушке (тип параметра) |  |  |  |
| Dev_dev/Mod/ProfMap.cp | проверен | 5 / 0 / 2 | 0 | 4s |  |
| Dev_dev/Mod/PtrInit.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Dev_dev/Mod/PushInt.cp | проверен | 0 / 1 / 1 | 4 | 1s |  |
| Dev_dev/Mod/Select.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksCtxCopy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksCtxVar.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksExclusiveCall.cp | проверен | 1 / 1 / 0 | 0 | 1s |  |
| Dev/Mod64/Compiler.cp | проверен | 0 / 0 / 0 | 0 | 0s | GUI |
| Dev/Mod64/HeapSpy.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| Dev/Mod64/Profiler__Win.cp | заблокирован | заглушка `WinMM` не разбирается: unexpected token '[' in module declarations (line 1112) |  |  |  |
| Dev/Mod/AlienTool.cp | заблокирован | процедура импорта `Services.GetTypeName` отброшена в заглушке (тип параметра) |  |  | GUI |
| Dev/Mod/Analyzer.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  | GUI |
| Dev/Mod/BootLinker.cp | проверен | 11 / 7 / 10 | 3 | 34s |  |
| Dev/Mod/Browser.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Dev/Mod/Chmod__Fbsd.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Dev/Mod/Chmod__Lin.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Dev/Mod/Chmod__Nbsd.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Dev/Mod/Chmod__Obsd.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Dev/Mod/Cmds.cp | заблокирован | процедура импорта `Services.GetTypeName` отброшена в заглушке (тип параметра) |  |  | GUI |
| Dev/Mod/Commanders.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Dev/Mod/Compiler64.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Dev/Mod/Compiler.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Dev/Mod/CPB.cp | тайм-аут | — |  | > 180 s |  |
| Dev/Mod/CPC486.cp | тайм-аут | — |  | > 180 s |  |
| Dev/Mod/CPCamd64.cp | тайм-аут | — |  | > 180 s |  |
| Dev/Mod/CPE.cp | тайм-аут | — |  | > 180 s |  |
| Dev/Mod/CPH.cp | проверен | 0 / 0 / 0 | 12 | 1s |  |
| Dev/Mod/CPL486.cp | тайм-аут | — |  | > 180 s |  |
| Dev/Mod/CPLamd64.cp | тайм-аут | — |  | > 180 s |  |
| Dev/Mod/CPM.cp | тайм-аут | — |  | > 180 s | GUI |
| Dev/Mod/CPP.cp | тайм-аут | — |  | > 180 s |  |
| Dev/Mod/CPS.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Dev/Mod/CPT.cp | заблокирован | разбор: invalid numeric literal '3rd' |  |  |  |
| Dev/Mod/CPUnwind.cp | проверен | 28 / 9 / 3 | 0 | 10s |  |
| Dev/Mod/CPV486.cp | тайм-аут | — |  | > 180 s |  |
| Dev/Mod/CPVamd64.cp | тайм-аут | — |  | > 180 s |  |
| Dev/Mod/Debug.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Dev/Mod/Decoder386.cp | заблокирован | undefined procedure 'SIZE' |  |  | GUI |
| Dev/Mod/Dependencies.cp | заблокирован | unknown type 'List' |  |  | GUI |
| Dev/Mod/HeapSpy.cp | заблокирован | the first argument of INC must be a variable |  |  | GUI |
| Dev/Mod/Inspector.cp | заблокирован | процедура импорта `Services.SameType` отброшена в заглушке (тип параметра) |  |  | GUI |
| Dev/Mod/Librarian.cp | проверен | 6 / 2 / 2 | 3 | 1s |  |
| Dev/Mod/LinkChk.cp | заблокирован | only pointers to records are supported (Oberon-07 pointer base types are records) |  |  | GUI |
| Dev/Mod/Linker1.cp | заблокирован | процедура импорта `Load64.VariableAddress` отброшена в заглушке (тип параметра) |  |  |  |
| Dev/Mod/Linker.cp | заблокирован | разбор: unexpected character '!' |  |  |  |
| Dev/Mod/LnkBase.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Dev/Mod/LnkLoad64.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Dev/Mod/LnkLoad.cp | заблокирован | тип импорта `LB.STRING` не выражен в заглушке |  |  |  |
| Dev/Mod/LnkResources.cp | заблокирован | процедура импорта `LB.Get4` отброшена в заглушке (тип параметра) |  |  |  |
| Dev/Mod/LnkWriteElf64.cp | заблокирован | процедура импорта `LB.AddName` отброшена в заглушке (тип параметра) |  |  |  |
| Dev/Mod/LnkWriteElf.cp | заблокирован | разбор: unexpected character '\\' |  |  |  |
| Dev/Mod/LnkWriteElfStatic.cp | заблокирован | разбор: unexpected character '\\' |  |  |  |
| Dev/Mod/LnkWritePe.cp | заблокирован | процедура импорта `LB.AddDllName` отброшена в заглушке (тип параметра) |  |  |  |
| Dev/Mod/Markers.cp | проверен | 55 / 10 / 32 | 57 | 61s | GUI |
| Dev/Mod/ModMap.cp | заблокирован | undefined procedure 'SIZE' |  |  |  |
| Dev/Mod/MsgSpy.cp | заблокирован | разбор: invalid numeric literal '3Qw7uP5PRPPNR9Rbf9b8R79FTvMf1uZlbcjRAktYcjRgp' |  |  | GUI |
| Dev/Mod/Packer.cp | тайм-аут | — |  | > 180 s | GUI |
| Dev/Mod/Profiler.cp | тайм-аут | — |  | > 180 s | GUI |
| Dev/Mod/Profiler__Lin.cp | заблокирован | разбор: expected ';', found 'INT' (89) |  |  |  |
| Dev/Mod/Profiler__Win.cp | заблокирован | заглушка `WinMM` не разбирается: unexpected token '[' in module declarations (line 1112) |  |  |  |
| Dev/Mod/RBrowser.cp | тайм-аут | — |  | > 180 s | GUI |
| Dev/Mod/References.cp | тайм-аут | — |  | > 180 s | GUI |
| Dev/Mod/Search.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Dev/Mod/Selectors.cp | проверен | 289 / 7 / 36 | 35 | 127s | GUI |
| Dev/Mod/SubTool.cp | проверен | 1 / 0 / 6 | 4 | 8s | GUI |
| Fbsd/Mod/Backends.cp | заблокирован | тип импорта `Gdk.GdkEventKey` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/Clipboard.cp | заблокирован | процедура импорта `Gtk.gtk_clipboard_get` отброшена в заглушке (тип параметра) |  |  | GUI |
| Fbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Fbsd/Mod/Dates.cp | заблокирован | unknown identifier 'Dates' in requires of DatesHook_DateToString |  |  |  |
| Fbsd/Mod/Dialog.cp | заблокирован | unknown constant 'GLib.G_DIR_SEPARATOR' |  |  | GUI |
| Fbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 1s |  |
| Fbsd/Mod/Files.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Fbsd/Mod/Fonts.cp | заблокирован | тип импорта `Pango.PangoFontDescription` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Util.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Fbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 2s |  |
| Fbsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Init.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 12s |  |
| Fbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Fbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (137) |  |  |  |
| Fbsd/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Fbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Fbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/PackedFiles.cp | заблокирован | unknown identifier 'HostFiles' in requires of Directory_FileList |  |  |  |
| Fbsd/Mod/Ports.cp | заблокирован | тип импорта `Gdk.GdkPixmap` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/RastersPng.cp | заблокирован | тип импорта `Gdk.GdkPixbuf` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/Registry.cp | проверен | 3 / 0 / 1 | 13 | 8s |  |
| Fbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fig/Mod/Basic.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  | GUI |
| Fig/Mod/Cmds.cp | заблокирован | процедура импорта `Services.GetTypeName` отброшена в заглушке (тип параметра) |  |  | GUI |
| Fig/Mod/Models.cp | заблокирован | unknown type 'ModelBase' |  |  | GUI |
| Fig/Mod/Points.cp | заблокирован | разбор: expected identifier, found '#' ('#') |  |  | GUI |
| Fig/Mod/Views.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  | GUI |
| Form/Mod/Cmds.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  | GUI |
| Form/Mod/Controllers.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  | GUI |
| Form/Mod/Gen.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Form/Mod/Models.cp | заблокирован | unknown type 'StdContext' |  |  | GUI |
| Form/Mod/Views.cp | заблокирован | unknown identifier 'FormModels' in requires of StdView_InitModel2 |  |  | GUI |
| Gl3d_dev/ModActive/Traffic.cp | проверен | 27 / 1 / 48 | 1 | 145s |  |
| Gl3d_dev/Mod/Audio.cp | заблокирован | operator '/' is not allowed in a constant expression |  |  |  |
| Gl3d_dev/ModWin/Win.cp | заблокирован | заглушка `WinMM` не разбирается: unexpected token '[' in module declarations (line 1112) |  |  |  |
| Gl3d/ModActive/City0Gui.cp | проверен | 0 / 0 / 0 | 8 | 0s |  |
| Gl3d/ModActive/Sky.cp | заблокирован | operator '/' is not allowed in a constant expression |  |  |  |
| Gl3d/ModActive/Traffic.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Gl3d/ModActive/TrafficGui.cp | проверен | 0 / 0 / 0 | 15 | 8s |  |
| Gl3d/Mod/Audio.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/AudioSynth.cp | проверен | 6 / 3 / 0 | 16 | 3s |  |
| Gl3d/Mod/Bench.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Gl3d/Mod/City0.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Gl3d/Mod/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Glf.cp | заблокирован | процедура импорта `Glx.Uniform1fR` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/Mod/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Glx.cp | проверен | 7 / 17 / 5 | 1 | 1s |  |
| Gl3d/Mod/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/Sdl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Test.cp | заблокирован | процедура импорта `Glx.UseProgram` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/ModWin/Audio.cp | заблокирован | заглушка `WinMM` не разбирается: unexpected token '[' in module declarations (line 1112) |  |  |  |
| Gl3d/Mod/Win.cp | проверен | 41 / 23 / 15 | 8 | 11s |  |
| Gl3d/ModWin/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/Glf.cp | заблокирован | процедура импорта `Glx.Uniform1fR` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/ModWin/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/Glx.cp | заблокирован | процедура импорта `WinApi.wglGetProcAddress` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/ModWin/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/ModWin/Sdl.cp | заблокирован | тип импорта `WinApi.HMODULE` не выражен в заглушке |  |  |  |
| Gl3d/ModWin/Win.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Iface/Mod/Ifaces.cp | проверен | 18 / 2 / 4 | 0 | 22s |  |
| Json/Mod/Api.cp | проверен | 0 / 5 / 0 | 0 | 1s |  |
| Json/Mod/Base.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Json/Mod/Bench.cp | проверен | 9 / 1 / 5 | 3 | 2s |  |
| Json/Mod/Dom.cp | тайм-аут | — |  | > 180 s |  |
| Json/Mod/Examples.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Json/Mod/Native.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Json/Mod/Test.cp | проверен | 9 / 1 / 5 | 3 | 1s |  |
| Json/Mod/TestDispatch.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Json/Mod/Write.cp | проверен | 91 / 25 / 9 | 24 | 6s |  |
| Kprobe_dev/Mod/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/B.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv_dev/Mod/Basic.cp | заблокирован | тип импорта `M.Bytes` не выражен в заглушке |  |  |  |
| Kv_dev/Mod/Bench.cp | заблокирован | процедура импорта `M.Rand` отброшена в заглушке (тип параметра) |  |  |  |
| Kv_dev/Mod/Crash.cp | заблокирован | тип импорта `M.Model` не выражен в заглушке |  |  |  |
| Kv_dev/Mod/Model.cp | заблокирован | procedure 'Model_Key' expects 2 argument(s), got 1 |  |  |  |
| Kv_dev/Mod/Tasks.cp | заблокирован | разбор: expected ')', found '.' ('.') |  |  |  |
| Kv_dev/Mod/Tree.cp | заблокирован | тип импорта `M.Model` не выражен в заглушке |  |  |  |
| Kv/ModActive/Db.cp | заблокирован | unknown type 'Tx' |  |  |  |
| Kv/ModActive/Fault.cp | проверен | 189 / 40 / 27 | 0 | 61s |  |
| Kv/ModActive/Lin.cp | проверен | 12 / 5 / 2 | 2 | 0s |  |
| Kv/ModActive/Pages.cp | тайм-аут | — |  | > 180 s |  |
| Kv/ModActive/Store.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Tree.cp | заблокирован | unknown type 'Node' |  |  |  |
| Lin_dev/Mod/Files.cp | заблокирован | type LinLibc.PtrDirent is not supported: pointer base type cannot be resolved |  |  |  |
| Lin_dev/Mod/ForeignNew.cp | проверен | 11 / 0 / 0 | 3 | 0s |  |
| Lin_dev/Mod/TrapChain.cp | проверен | 0 / 12 / 0 | 1 | 3s |  |
| Lin_dev/Mod/WaylandProbe.cp | заблокирован | field StdWindows.Window^.backend has an unsupported type: unknown type 'WindowBackend' |  |  | GUI |
| Lin/Mod64Active/Kernel.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Lin/Mod64Active/Os.cp | заблокирован | процедура импорта `Net.htons` отброшена в заглушке (тип параметра) |  |  |  |
| Lin/Mod64/Backends.cp | заблокирован | тип импорта `Gtk.GtkWindow` не выражен в заглушке |  |  | GUI |
| Lin/Mod64/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Files64.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Lin/Mod64/Files.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Lin/Mod64/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk3Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk3Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk3Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk4Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk4Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk4Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Kernel.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Lin/Mod64/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/ModActive/Console.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Lin/ModActive/Init.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Lin/ModActive/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (137) |  |  |  |
| Lin/ModActive/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/ModActive/Os.cp | заблокирован | процедура импорта `Libc.__xstat64` отброшена в заглушке (тип параметра) |  |  |  |
| Lin/ModActive/Pace.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  |  |
| Lin/ModActive/Threads.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Backends.cp | заблокирован | тип импорта `Gtk.GtkWindow` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Clipboard.cp | заблокирован | тип импорта `GLib.PString` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Lin/Mod/Dates.cp | заблокирован | unknown identifier 'Dates' in requires of DatesHook_DateToString |  |  |  |
| Lin/Mod/Dialog.cp | заблокирован | unknown constant 'GLib.G_DIR_SEPARATOR' |  |  | GUI |
| Lin/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 0s |  |
| Lin/Mod/Fenv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/FileDrops.cp | заблокирован | тип импорта `Gtk.GtkWidget` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Files64.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Lin/Mod/Files.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Lin/Mod/Fonts.cp | заблокирован | тип импорта `Pango.PangoFontDescription` не выражен в заглушке |  |  | GUI |
| Lin/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Util.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Lin/Mod/Gtk3Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk3Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk3Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk3Util.cp | заблокирован | тип импорта `Gtk.GtkWidget` не выражен в заглушке |  |  |  |
| Lin/Mod/Gtk4Bootstrap.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Lin/Mod/Gtk4Files.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4IO.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Util.cp | заблокирован | тип импорта `Gdk.PString` не выражен в заглушке |  |  |  |
| Lin/Mod/Gtk4X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gui.cp | заблокирован | процедура импорта `Gtk.gtk_message_dialog_new` отброшена в заглушке (тип параметра) |  |  |  |
| Lin/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Init.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Lin/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 15s |  |
| Lin/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Lin/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (137) |  |  |  |
| Lin/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Lin/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Lin/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/PackedFiles.cp | заблокирован | unknown identifier 'HostFiles' in requires of Directory_FileList |  |  |  |
| Lin/Mod/Ports.cp | заблокирован | тип импорта `Gtk.GtkDrawingArea` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Printers.cp | заблокирован | разбор: unexpected token 'IDENT' in module declarations |  |  | GUI |
| Lin/Mod/PrintPorts.cp | заблокирован | тип импорта `C.cairo_t` не выражен в заглушке |  |  | GUI |
| Lin/Mod/RastersPng.cp | заблокирован | тип импорта `Gdk.GdkPixbuf` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Registry.cp | проверен | 4 / 0 / 1 | 13 | 10s |  |
| Lin/Mod/Rt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Mdi/Mod64/Config.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Mdi/Mod64/Init.cp | проверен | 0 / 0 / 0 | 2 | 1s |  |
| Mdi/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Mdi/Mod64/Menus.cp | заблокирован | разбор: expected ';', found 'INT' (104) |  |  | GUI |
| Mdi/Mod64/ShowHook.cp | заблокирован | процедура импорта `WinApi.SetWindowTextW` отброшена в заглушке (тип параметра) |  |  | GUI |
| Mdi/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Mdi/Mod/Init.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Mdi/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Mdi/Mod/Menus.cp | заблокирован | разбор: expected ';', found 'INT' (219) |  |  | GUI |
| Mdi/Mod/ShowHook.cp | заблокирован | процедура импорта `WinDialog.ShowOleStatus` отброшена в заглушке (тип параметра) |  |  | GUI |
| Nbsd/Mod/Backends.cp | заблокирован | тип импорта `Gdk.GdkEventKey` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/Clipboard.cp | заблокирован | процедура импорта `Gtk.gtk_clipboard_get` отброшена в заглушке (тип параметра) |  |  | GUI |
| Nbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Nbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Nbsd/Mod/Dates.cp | заблокирован | unknown identifier 'Dates' in requires of DatesHook_DateToString |  |  |  |
| Nbsd/Mod/Dialog.cp | заблокирован | unknown constant 'GLib.G_DIR_SEPARATOR' |  |  | GUI |
| Nbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 0s |  |
| Nbsd/Mod/Files64.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Nbsd/Mod/Files.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Nbsd/Mod/Fonts.cp | заблокирован | тип импорта `Pango.PangoFontDescription` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Util.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Nbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 2s |  |
| Nbsd/Mod/Init.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 12s |  |
| Nbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Nbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (137) |  |  |  |
| Nbsd/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Nbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Nbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/PackedFiles.cp | заблокирован | unknown identifier 'HostFiles' in requires of Directory_FileList |  |  |  |
| Nbsd/Mod/Ports.cp | заблокирован | тип импорта `Gdk.GdkPixmap` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/RastersPng.cp | заблокирован | тип импорта `Gdk.GdkPixbuf` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/Registry.cp | проверен | 3 / 0 / 1 | 13 | 10s |  |
| Nbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Backends.cp | заблокирован | тип импорта `Gdk.GdkEventKey` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/Clipboard.cp | заблокирован | процедура импорта `Gtk.gtk_clipboard_get` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Obsd/Mod/Dates.cp | заблокирован | unknown identifier 'Dates' in requires of DatesHook_DateToString |  |  |  |
| Obsd/Mod/Dialog.cp | заблокирован | unknown constant 'GLib.G_DIR_SEPARATOR' |  |  | GUI |
| Obsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 0s |  |
| Obsd/Mod/Files64.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Obsd/Mod/Files.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Obsd/Mod/Fonts.cp | заблокирован | тип импорта `Pango.PangoFontDescription` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Util.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Obsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 2s |  |
| Obsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Init.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 11s |  |
| Obsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (137) |  |  |  |
| Obsd/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Obsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Obsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/PackedFiles.cp | заблокирован | unknown identifier 'HostFiles' in requires of Directory_FileList |  |  |  |
| Obsd/Mod/Ports.cp | заблокирован | тип импорта `Gdk.GdkPixmap` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/RastersPng.cp | заблокирован | тип импорта `Gdk.GdkPixbuf` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/Registry.cp | проверен | 3 / 0 / 1 | 13 | 9s |  |
| Obsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obx_dev/Mod64/Ants.cp | тайм-аут | — |  | > 180 s |  |
| Obx_dev/Mod64/AntsGui.cp | проверен | 3 / 0 / 1 | 7 | 1s |  |
| Obx_dev/Mod64/City.cp | тайм-аут | — |  | > 180 s |  |
| Obx_dev/Mod64/CityFile.cp | проверен | 0 / 0 / 5 | 0 | 0s |  |
| Obx_dev/Mod64/CityGui.cp | проверен | 0 / 0 / 3 | 3 | 2s |  |
| Obx_dev/Mod64/CityMap.cp | тайм-аут | — |  | > 180 s |  |
| Obx_dev/Mod64/CitySnap.cp | тайм-аут | — |  | > 180 s |  |
| Obx_dev/Mod64/Events.cp | проверен | 9 / 0 / 0 | 0 | 1s |  |
| Obx_dev/Mod64/Life.cp | тайм-аут | — |  | > 180 s |  |
| Obx_dev/Mod64/LifeFile.cp | проверен | 3 / 0 / 3 | 0 | 3s |  |
| Obx_dev/Mod64/LifeGui.cp | проверен | 0 / 0 / 1 | 2 | 0s |  |
| Obx_dev/Mod64/LifeNet.cp | проверен | 15 / 4 / 10 | 8 | 98s |  |
| Obx_dev/Mod64/LifeSnap.cp | тайм-аут | — |  | > 180 s |  |
| Obx_dev/Mod64/TrafficCity.cp | проверен | 10 / 2 / 20 | 6 | 53s |  |
| Obx_dev/Mod64/TrafficCityFile.cp | проверен | 0 / 0 / 6 | 0 | 0s |  |
| Obx_dev/Mod64/Traffic.cp | тайм-аут | — |  | > 180 s |  |
| Obx_dev/Mod64/TrafficGui.cp | проверен | 0 / 0 / 1 | 2 | 1s |  |
| Obx_dev/Mod64/TrafficTransit.cp | проверен | 36 / 1 / 24 | 17 | 58s |  |
| Obx_dev/Mod64/WebApp.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Obx_dev/Mod64/WebElm.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Obx_dev/Mod64/WebForm.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Obx_dev/Mod64/WebFormWin.cp | проверен | 23 / 1 / 24 | 0 | 18s | GUI |
| Obx_dev/Mod64/WebMulti.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Obx_dev/Mod/Ifaces.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Obx_dev/Mod/IfacesUnload.cp | заблокирован | процедура импорта `Printables.Print` отброшена в заглушке (тип параметра) |  |  |  |
| Obx_dev/Mod/Sun.cp | проверен | 0 / 0 / 0 | 12 | 0s |  |
| Obx_dev/Mod/Visitor.cp | заблокирован | процедура импорта `Visitor.Visit` отброшена в заглушке (тип параметра) |  |  |  |
| Obx/Mod64Active/Actor12.cp | проверен | 2 / 5 / 0 | 1 | 0s |  |
| Obx/Mod64Active/Actor13.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obx/Mod64Active/Actor14.cp | проверен | 0 / 0 / 0 | 5 | 0s |  |
| Obx/Mod64Active/Actor15.cp | проверен | 6 / 6 / 6 | 7 | 1s |  |
| Obx/Mod64Active/Actor16.cp | заблокирован | процедура импорта `ActorV.SpawnWith` отброшена в заглушке (тип параметра) |  |  |  |
| Obx/Mod64Active/Ants.cp | тайм-аут | — |  | > 180 s |  |
| Obx/Mod64Active/AntsNode.cp | тайм-аут | — |  | > 180 s |  |
| Obx/Mod64Active/AntsView.cp | тайм-аут | — |  | > 180 s | GUI |
| Obx/Mod64Active/Bank0.cp | проверен | 8 / 0 / 7 | 0 | 1s |  |
| Obx/Mod64Active/Bank1.cp | проверен | 39 / 11 / 3 | 0 | 3s |  |
| Obx/Mod64Active/Bank2.cp | проверен | 43 / 7 / 18 | 0 | 2s |  |
| Obx/Mod64Active/Bank3.cp | заблокирован | unknown type 'Account' |  |  |  |
| Obx/Mod64Active/Bank4.cp | проверен | 6 / 0 / 0 | 5 | 1s |  |
| Obx/Mod64Active/Bank5.cp | проверен | 54 / 2 / 15 | 0 | 13s |  |
| Obx/Mod64Active/Bank6.cp | проверен | 19 / 0 / 12 | 0 | 8s |  |
| Obx/Mod64Active/BankCtx.cp | заблокирован | unknown type 'Account' |  |  |  |
| Obx/Mod64Active/BufCtx.cp | заблокирован | unknown type 'Room' |  |  |  |
| Obx/Mod64Active/Chan0.cp | проверен | 14 / 2 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Chan1.cp | проверен | 20 / 2 / 6 | 0 | 2s |  |
| Obx/Mod64Active/Chan2.cp | проверен | 5 / 2 / 8 | 0 | 2s |  |
| Obx/Mod64Active/City.cp | заблокирован | unknown identifier 'Map' in requires of InitMap |  |  |  |
| Obx/Mod64Active/CityMap.cp | тайм-аут | — |  | > 180 s |  |
| Obx/Mod64Active/CityView.cp | проверен | 93 / 5 / 5 | 7 | 15s | GUI |
| Obx/Mod64Active/Computon.cp | проверен | 11 / 1 / 3 | 0 | 0s |  |
| Obx/Mod64Active/DownChan.cp | проверен | 50 / 0 / 9 | 0 | 5s |  |
| Obx/Mod64Active/DownCtx.cp | проверен | 90 / 1 / 10 | 0 | 3s |  |
| Obx/Mod64Active/Event0.cp | проверен | 37 / 2 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Event1.cp | заблокирован | unknown type 'Server' |  |  |  |
| Obx/Mod64Active/Event2.cp | проверен | 44 / 5 / 12 | 0 | 5s |  |
| Obx/Mod64Active/Event3.cp | проверен | 53 / 4 / 6 | 0 | 5s |  |
| Obx/Mod64Active/Event4.cp | проверен | 29 / 1 / 5 | 0 | 2s |  |
| Obx/Mod64Active/Event5.cp | тайм-аут | — |  | > 180 s |  |
| Obx/Mod64Active/File.cp | проверен | 6 / 3 / 0 | 4 | 0s |  |
| Obx/Mod64Active/Kv0.cp | проверен | 0 / 1 / 2 | 2 | 0s |  |
| Obx/Mod64Active/Kv1.cp | тайм-аут | — |  | > 180 s |  |
| Obx/Mod64Active/Kv2.cp | проверен | 0 / 0 / 3 | 4 | 1s |  |
| Obx/Mod64Active/Life.cp | заблокирован | undefined procedure 'SIZE' |  |  |  |
| Obx/Mod64Active/LifeView.cp | проверен | 66 / 0 / 0 | 7 | 16s | GUI |
| Obx/Mod64Active/Once.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Obx/Mod64Active/PipeCtx.cp | проверен | 54 / 2 / 13 | 0 | 7s |  |
| Obx/Mod64Active/Proto0.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Restart.cp | проверен | 8 / 1 / 5 | 1 | 2s |  |
| Obx/Mod64Active/Select0.cp | проверен | 11 / 0 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Stm0.cp | проверен | 5 / 0 / 0 | 3 | 0s |  |
| Obx/Mod64Active/Stm1.cp | проверен | 0 / 0 / 2 | 3 | 0s |  |
| Obx/Mod64Active/Stm2.cp | проверен | 4 / 0 / 2 | 4 | 0s |  |
| Obx/Mod64Active/Tasks0.cp | проверен | 3 / 1 / 1 | 0 | 1s |  |
| Obx/Mod64Active/Tasks1.cp | проверен | 2 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks2.cp | заблокирован | unknown type 'Done' |  |  |  |
| Obx/Mod64Active/Tasks3.cp | проверен | 15 / 0 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Tasks4.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod64Active/TrafficBld.cp | тайм-аут | — |  | > 180 s |  |
| Obx/Mod64Active/TrafficBus.cp | проверен | 20 / 18 / 0 | 3 | 1s |  |
| Obx/Mod64Active/TrafficCity.cp | заблокирован | unknown identifier 'T' in requires of Hour |  |  |  |
| Obx/Mod64Active/Traffic.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Obx/Mod64Active/TrafficDem.cp | тайм-аут | — |  | > 180 s |  |
| Obx/Mod64Active/TrafficLc.cp | тайм-аут | — |  | > 180 s |  |
| Obx/Mod64Active/TrafficMap.cp | заблокирован | unknown type 'Ints' |  |  |  |
| Obx/Mod64Active/TrafficPed.cp | заблокирован | unknown identifier 'Map' in requires of Open |  |  |  |
| Obx/Mod64Active/TrafficView.cp | проверен | 75 / 0 / 4 | 7 | 12s | GUI |
| Obx/Mod64Active/WebApp.cp | проверен | 31 / 7 / 36 | 1 | 5s |  |
| Obx/Mod64Active/WebElm.cp | проверен | 34 / 3 / 3 | 3 | 3s |  |
| Obx/Mod64Active/WebForm.cp | проверен | 5 / 0 / 0 | 2 | 1s |  |
| Obx/Mod64Active/WebFormWin.cp | проверен | 50 / 17 / 10 | 13 | 52s | GUI |
| Obx/Mod64Active/WebMulti.cp | проверен | 3 / 3 / 1 | 7 | 1s |  |
| Obx/Mod64Active/Work0.cp | проверен | 0 / 0 / 2 | 1 | 0s |  |
| Obx/Mod/Actions.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Address0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Address1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Address2.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obx/Mod/Ascii.cp | проверен | 42 / 11 / 8 | 3 | 29s | GUI |
| Obx/Mod/BlackBox.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Obx/Mod/Buttons.cp | тайм-аут | — |  | > 180 s | GUI |
| Obx/Mod/Calc.cp | заблокирован | разбор: invalid numeric literal '16THEN' |  |  | GUI |
| Obx/Mod/Caps.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Cas0.cp | заблокирован | процедура импорта `CasHash.ToHex` отброшена в заглушке (тип параметра) |  |  |  |
| Obx/Mod/Cas1.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Obx/Mod/Cas2.cp | проверен | 14 / 5 / 18 | 0 | 2s |  |
| Obx/Mod/Comparables.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Obx/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/ContIter.cp | проверен | 5 / 0 / 1 | 0 | 1s | GUI |
| Obx/Mod/Controls.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obx/Mod/ControlShifter.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Obx/Mod/Conv.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  | GUI |
| Obx/Mod/Count0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Count1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ctrls.cp | тайм-аут | — |  | > 180 s | GUI |
| Obx/Mod/Cubes.cp | заблокирован | процедура импорта `Views.Omnicast` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obx/Mod/Db.cp | проверен | 7 / 0 / 1 | 2 | 7s | GUI |
| Obx/Mod/Dialog.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  |  |
| Obx/Mod/Fact.cp | заблокирован | type Integers.Integer is not supported: pointer base type cannot be resolved |  |  | GUI |
| Obx/Mod/FileTree.cp | заблокирован | процедура импорта `Dialog.UpdateList` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obx/Mod/FldCtrls.cp | тайм-аут | — |  | > 180 s | GUI |
| Obx/Mod/Graphs.cp | заблокирован | unknown identifier 'Model' in requires of View_CopyFromModelView |  |  | GUI |
| Obx/Mod/Hello0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Hello1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/LabelLister.cp | проверен | 4 / 0 / 3 | 0 | 4s | GUI |
| Obx/Mod/Lines.cp | заблокирован | unknown identifier 'Model' in requires of View_CopyFromModelView |  |  | GUI |
| Obx/Mod/Links.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Lookup0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Lookup1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/MMerge.cp | тайм-аут | — |  | > 180 s | GUI |
| Obx/Mod/Omosi.cp | тайм-аут | — |  | > 180 s | GUI |
| Obx/Mod/Open0.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Open1.cp | проверен | 0 / 0 / 0 | 3 | 7s | GUI |
| Obx/Mod/Orders.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obx/Mod/ParCmd.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Patterns.cp | проверен | 125 / 1 / 8 | 0 | 4s | GUI |
| Obx/Mod/PDBRep0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep2.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/PDBRep3.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/PDBRep4.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PhoneDB.cp | проверен | 10 / 1 / 2 | 0 | 1s |  |
| Obx/Mod/PhoneUI1.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  |  |
| Obx/Mod/PhoneUI.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  |  |
| Obx/Mod/Pi.cp | заблокирован | type Int.Integer is not supported: pointer base type cannot be resolved |  |  |  |
| Obx/Mod/Points.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Obx/Mod/Printables.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Obx/Mod/Random.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Obx/Mod/RatCalc.cp | заблокирован | type Integers.Integer is not supported: pointer base type cannot be resolved |  |  | GUI |
| Obx/Mod/Sample.cp | проверен | 3 / 3 / 0 | 0 | 0s |  |
| Obx/Mod/Scroll.cp | заблокирован | разбор: invalid numeric literal '0THEN' |  |  | GUI |
| Obx/Mod/Stores.cp | заблокирован | calls through procedure variables or fields are not supported |  |  |  |
| Obx/Mod/Sun.cp | проверен | 46 / 25 / 0 | 8 | 2s |  |
| Obx/Mod/Tabs.cp | проверен | 3 / 2 / 6 | 1 | 2s | GUI |
| Obx/Mod/TabViews.cp | заблокирован | процедура импорта `ObxCalc.New` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obx/Mod/Tickers.cp | заблокирован | процедура импорта `Views.Omnicast` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obx/Mod/Trap.cp | проверен | 0 / 0 / 2 | 0 | 1s | GUI |
| Obx/Mod/Twins.cp | заблокирован | unknown type 'View' |  |  | GUI |
| Obx/Mod/UnitConv.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obx/Mod/Views0.cp | проверен | 0 / 1 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views10.cp | проверен | 284 / 4 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views11.cp | проверен | 294 / 5 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views12.cp | проверен | 321 / 8 / 1 | 0 | 10s | GUI |
| Obx/Mod/Views13.cp | проверен | 86 / 10 / 1 | 23 | 4s | GUI |
| Obx/Mod/Views14.cp | проверен | 176 / 12 / 2 | 3 | 10s | GUI |
| Obx/Mod/Views1.cp | проверен | 44 / 1 / 0 | 0 | 1s | GUI |
| Obx/Mod/Views2.cp | проверен | 154 / 1 / 0 | 0 | 6s | GUI |
| Obx/Mod/Views3.cp | проверен | 176 / 1 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views4.cp | проверен | 253 / 1 / 0 | 0 | 11s | GUI |
| Obx/Mod/Views5.cp | тайм-аут | — |  | > 180 s | GUI |
| Obx/Mod/Views6.cp | тайм-аут | — |  | > 180 s | GUI |
| Obx/Mod/Visitor.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Obx/Mod/Wrappers.cp | проверен | 94 / 3 / 0 | 1 | 17s | GUI |
| Ole/Mod/Client.cp | заблокирован | разбор: expected ')', found '.' ('.') |  |  | GUI |
| Ole/Mod/Data.cp | заблокирован | тип импорта `WinOle.STGMEDIUM` не выражен в заглушке |  |  | GUI |
| Ole/Mod/Server.cp | заблокирован | unknown constant 'WinOle.OLEMISC_RECOMPOSEONRESIZE' |  |  | GUI |
| Ole/Mod/Storage.cp | заблокирован | разбор: unexpected character '?' |  |  | GUI |
| Ole/Mod/Views.cp | заблокирован | тип импорта `COM.GUID` не выражен в заглушке |  |  | GUI |
| Ole/Mod/Windows.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Paket/Mod/Controller.cp | заблокирован | процедура импорта `PaketFeed.DownloadFeed` отброшена в заглушке (тип параметра) |  |  | GUI |
| Paket/Mod/Decode.cp | проверен | 2 / 0 / 1 | 2 | 13s | GUI |
| Paket/Mod/Feed.cp | проверен | 4 / 0 / 2 | 0 | 1s |  |
| Paket/Mod/Files.cp | проверен | 6 / 1 / 3 | 3 | 10s | GUI |
| Paket/Mod/Http.cp | заблокирован | unknown type 'Downloading' |  |  | GUI |
| Paket/Mod/Model.cp | заблокирован | unknown type 'PackageList' |  |  |  |
| Paket/Mod/Reader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Paket/Mod/View.cp | проверен | 6 / 1 / 1 | 3 | 56s | GUI |
| Raft_dev/Mod/Bench.cp | заблокирован | тип импорта `Core.Entries` не выражен в заглушке |  |  |  |
| Raft_dev/Mod/Sim.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Raft_dev/Mod/VMembers.cp | тайм-аут | — |  | > 180 s |  |
| Raft_dev/Mod/VNet.cp | проверен | 16 / 12 / 1 | 12 | 20s |  |
| Raft_dev/Mod/VNode.cp | заблокирован | тип импорта `Core.Entries` не выражен в заглушке |  |  |  |
| Raft_dev/Mod/VNodeTcp.cp | заблокирован | calls through procedure variables or fields are not supported |  |  |  |
| Raft_dev/Mod/VPort.cp | тайм-аут | — |  | > 180 s |  |
| Raft_dev/Mod/VSim.cp | тайм-аут | — |  | > 180 s |  |
| Raft/ModActive/Core.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Raft/ModActive/KvStorage.cp | заблокирован | тип импорта `Core.Entries` не выражен в заглушке |  |  |  |
| Raft/ModActive/Sm.cp | проверен | 32 / 14 / 4 | 5 | 2s |  |
| Raft/ModActive/Storage.cp | заблокирован | тип импорта `Core.Entries` не выражен в заглушке |  |  |  |
| Raft/ModActive/VLog.cp | тайм-аут | — |  | > 180 s |  |
| Raft/ModActive/VMembers.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Raft/ModActive/VNode.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Raft/ModActive/VNodeTcp.cp | заблокирован | unknown type 'Wire' |  |  |  |
| Raft/ModActive/VStore.cp | заблокирован | тип импорта `Core.Entries` не выражен в заглушке |  |  |  |
| Robust_dev/Mod64/Client.cp | проверен | 32 / 4 / 5 | 0 | 3s |  |
| Robust_dev/Mod64/Parallel.cp | заблокирован | процедура импорта `Robust_devClient.Sum` отброшена в заглушке (тип параметра) |  |  |  |
| Robust/Mod64Active/Parallel.cp | проверен | 6 / 3 / 2 | 0 | 2s |  |
| Sql/Mod/Browser.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| Sql/Mod/Controls.cp | заблокирован | calls through procedure variables or fields are not supported |  |  | GUI |
| Sql/Mod/DB.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Sql/Mod/Drivers.cp | проверен | 22 / 4 / 3 | 0 | 6s |  |
| Sql/Mod/ObxDB.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  |  |
| Sql/Mod/ObxExt.cp | проверен | 1 / 4 / 12 | 0 | 1s |  |
| Sql/Mod/ObxGen.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| Sql/Mod/ObxInit.cp | проверен | 42 / 0 / 0 | 0 | 1s |  |
| Sql/Mod/ObxNets.cp | проверен | 72 / 5 / 16 | 0 | 40s |  |
| Sql/Mod/ObxTab.cp | проверен | 15 / 0 / 3 | 2 | 5s | GUI |
| Sql/Mod/ObxUI.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  |  |
| Sql/Mod/ObxViews.cp | тайм-аут | — |  | > 180 s | GUI |
| Std/Mod64/Loader.cp | проверен | 47 / 5 / 18 | 12 | 28s |  |
| Std/Mod/Api.cp | тайм-аут | — |  | > 180 s | GUI |
| Std/Mod/CFrames.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| Std/Mod/Clocks.cp | заблокирован | процедура импорта `Views.Omnicast` отброшена в заглушке (тип параметра) |  |  | GUI |
| Std/Mod/Cmds.cp | заблокирован | разбор: unexpected character '∀' |  |  | GUI |
| Std/Mod/Coder.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  | GUI |
| Std/Mod/ColorDialog.cp | проверен | 44 / 0 / 0 | 27 | 9s | GUI |
| Std/Mod/Config.cp | заблокирован | процедура импорта `StdGrids.NewDivider` отброшена в заглушке (тип параметра) |  |  | GUI |
| Std/Mod/Debug.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Std/Mod/Dialog.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| Std/Mod/Documents.cp | заблокирован | разбор: unterminated string literal |  |  | GUI |
| Std/Mod/FilesBrowser.cp | заблокирован | разбор: expected ')', found '.' ('.') |  |  | GUI |
| Std/Mod/Folds.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  | GUI |
| Std/Mod/Grids.cp | заблокирован | unknown type 'Context' |  |  | GUI |
| Std/Mod/Headers.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  | GUI |
| Std/Mod/Inflate.cp | проверен | 252 / 14 / 14 | 15 | 20s |  |
| Std/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Std/Mod/Links.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  | GUI |
| Std/Mod/Loader.cp | тайм-аут | — |  | > 180 s |  |
| Std/Mod/Log.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| Std/Mod/Menus.cp | заблокирован | unknown type 'LineView' |  |  | GUI |
| Std/Mod/MenuTool.cp | тайм-аут | — |  | > 180 s | GUI |
| Std/Mod/Pictures.cp | проверен | 295 / 8 / 2 | 5 | 22s | GUI |
| Std/Mod/Rasters.cp | заблокирован | разбор: expected ';', found 'INT' (15) |  |  | GUI |
| Std/Mod/RastersPng.cp | тайм-аут | — |  | > 180 s | GUI |
| Std/Mod/Registry.cp | проверен | 8 / 0 / 0 | 0 | 0s |  |
| Std/Mod/Scrollbars.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| Std/Mod/Scrollers.cp | заблокирован | unknown type 'View' |  |  | GUI |
| Std/Mod/Stamps.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  | GUI |
| Std/Mod/StdCFrames.cp | заблокирован | разбор: expected ')', found '.' ('.') |  |  | GUI |
| Std/Mod/TabFrames.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Std/Mod/Tables.cp | заблокирован | unknown type 'Selection' |  |  | GUI |
| Std/Mod/TabViews.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  | GUI |
| Std/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 11 | 6s | GUI |
| Std/Mod/Tiles.cp | заблокирован | разбор: expected ':', found '.' ('.') |  |  | GUI |
| Std/Mod/ViewSizer.cp | заблокирован | процедура импорта `Services.GetTypeName` отброшена в заглушке (тип параметра) |  |  | GUI |
| Std/Mod/Windows.cp | заблокирован | unknown type 'Hook' |  |  | GUI |
| System_dev/Mod64Active/ThreadRegBench.cp | заблокирован | процедура импорта `System_devClock.now` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod64Active/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod64Active/WinTasks.cp | заблокирован | процедура импорта `Kernel.AllocStack` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod64Active/WinThreadHeap.cp | заблокирован | процедура импорта `Kernel.RegisterThread` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod64/Bench.cp | заблокирован | процедура импорта `System_devClock.now` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod64/Clock.cp | заблокирован | процедура импорта `System_devCRaw.c_now` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod64/Co.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  |  |
| System_dev/Mod64/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod64/SchedTrap.cp | проверен | 24 / 6 / 3 | 1 | 3s |  |
| System_dev/Mod64/StackDirs.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  |  |
| System_dev/Mod64/TasksObj.cp | заблокирован | unknown type 'Lock' |  |  |  |
| System_dev/Mod64/TasksSim.cp | заблокирован | undefined procedure 'SIZE' |  |  | GUI |
| System_dev/Mod64/UnloadCode.cp | проверен | 11 / 2 / 0 | 0 | 0s |  |
| System_dev/Mod64/Unload.cp | заблокирован | процедура импорта `System_devUnloadCode.New` отброшена в заглушке (тип параметра) |  |  | GUI |
| System_dev/Mod/ActionTrap.cp | проверен | 3 / 3 / 6 | 0 | 1s |  |
| System_dev/ModActive/Os.cp | проверен | 13 / 14 / 25 | 8 | 11s |  |
| System_dev/ModActive/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod/Basic.cp | проверен | 29 / 1 / 0 | 0 | 3s |  |
| System_dev/Mod/Clock.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/Co.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  |  |
| System_dev/Mod/CoTests.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod/GcBench.cp | заблокирован | процедура импорта `System_devClock.now` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/GcMany.cp | заблокирован | undefined procedure 'SIZE' |  |  |  |
| System_dev/Mod/GcStack.cp | заблокирован | процедура импорта `Kernel.StackOf` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/GcStacks.cp | заблокирован | процедура импорта `System_devClock.now` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/Heap.cp | проверен | 14 / 1 / 2 | 1 | 1s |  |
| System_dev/Mod/Hooks.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| System_dev/Mod/InHeap.cp | проверен | 71 / 11 / 13 | 0 | 8s |  |
| System_dev/Mod/Int64.cp | проверен | 0 / 2 / 0 | 5 | 1s |  |
| System_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Perf.cp | заблокирован | процедура импорта `System_devClock.now` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/PinCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinFree.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod/PinHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Pins.cp | проверен | 102 / 0 / 1 | 2 | 165s |  |
| System_dev/Mod/Pump.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| System_dev/Mod/Regs.cp | проверен | 12 / 1 / 0 | 0 | 0s |  |
| System_dev/Mod/Support.cp | проверен | 11 / 3 / 0 | 0 | 5s |  |
| System_dev/Mod/Tasks.cp | заблокирован | процедура импорта `System_devClock.now` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/ThreadBench.cp | заблокирован | процедура импорта `Kernel.RegisterThread` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/ThreadHeap.cp | заблокирован | процедура импорта `Kernel.RegisterThread` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/TombCode.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod/Tomb.cp | проверен | 2 / 0 / 3 | 5 | 0s |  |
| System_dev/Mod/TombHold.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| System_dev/Mod/Trap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/TrapStack.cp | заблокирован | процедура импорта `System_devCo.co_yield` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/TryTrap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/UnloadGuardCode.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| System_dev/Mod/UnloadGuard.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| System_dev/Mod/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/ModWin/WinPace.cp | заблокирован | тип импорта `WinApi.MSG` не выражен в заглушке |  |  |  |
| System_dev/Mod/WorkerThread.cp | заблокирован | процедура импорта `LinKernel.SetWorkerTrap` отброшена в заглушке (тип параметра) |  |  |  |
| System/Mod64Active/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (219) |  |  |  |
| System/Mod64Active/Taskarch.cp | заблокирован | разбор: expected ';', found 'INT' (72) |  |  |  |
| System/Mod64/Int64.cp | проверен | 0 / 1 / 0 | 0 | 1s |  |
| System/Mod64/Kernel64.cp | проверен | 0 / 1 / 0 | 5 | 4s |  |
| System/Mod64/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (219) |  |  |  |
| System/Mod64/Math.cp | заблокирован | разбор: expected ';', found 'INT' (223) |  |  |  |
| System/Mod64/Stores64.cp | заблокирован | calls through procedure variables or fields are not supported |  |  |  |
| System/ModActive/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (219) |  |  |  |
| System/ModActive/Os.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Poller.cp | проверен | 2 / 0 / 0 | 2 | 0s |  |
| System/ModActive/Taskarch.cp | заблокирован | разбор: expected ';', found 'INT' (139) |  |  |  |
| System/ModActive/Tasks.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  | GUI |
| System/Mod/Console.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| System/Mod/Containers.cp | заблокирован | разбор: expected identifier, found '.' ('.') |  |  | GUI |
| System/Mod/Controllers.cp | заблокирован | unknown type 'WaitAction' |  |  | GUI |
| System/Mod/Controls.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| System/Mod/Converters.cp | заблокирован | unknown identifier 'Stores' in requires of Export |  |  |  |
| System/Mod/Dates.cp | проверен | 42 / 26 / 1 | 0 | 24s |  |
| System/Mod/Dialog.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| System/Mod/Documents.cp | заблокирован | разбор: expected identifier, found '#' ('#') |  |  | GUI |
| System/Mod/Files64.cp | проверен | 3 / 0 / 0 | 0 | 0s |  |
| System/Mod/Files.cp | проверен | 3 / 0 / 0 | 0 | 0s |  |
| System/Mod/Fonts.cp | проверен | 5 / 0 / 0 | 0 | 0s |  |
| System/Mod/In.cp | проверен | 2 / 1 / 0 | 3 | 0s | GUI |
| System/Mod/Int64.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| System/Mod/Integers.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| System/Mod/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (219) |  |  |  |
| System/Mod/Librarian.cp | проверен | 6 / 1 / 3 | 2 | 1s |  |
| System/Mod/Log.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| System/Mod/Loop.cp | проверен | 2 / 1 / 8 | 0 | 32s |  |
| System/Mod/Math.cp | заблокирован | разбор: expected ';', found 'INT' (223) |  |  |  |
| System/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| System/Mod/Meta.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| System/Mod/Models.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| System/Mod/Ports.cp | проверен | 150 / 94 / 33 | 1 | 6s | GUI |
| System/Mod/Printers.cp | проверен | 13 / 0 / 0 | 0 | 0s | GUI |
| System/Mod/Printing.cp | проверен | 15 / 3 / 15 | 6 | 15s | GUI |
| System/Mod/Properties.cp | заблокирован | unknown identifier 'Views' in requires of PreferredSize |  |  | GUI |
| System/Mod/Sequencers.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| System/Mod/Services.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| System/Mod/SMath.cp | заблокирован | разбор: expected ';', found 'INT' (223) |  |  |  |
| System/Mod/Stores64.cp | заблокирован | calls through procedure variables or fields are not supported |  |  |  |
| System/Mod/Stores.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| System/Mod/Strings.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| System/Mod/Utf.cp | проверен | 35 / 1 / 1 | 1 | 2s |  |
| System/Mod/Views.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  | GUI |
| System/Mod/Windows.cp | заблокирован | unknown type 'WaitAction' |  |  | GUI |
| Text/Mod/Cmds.cp | заблокирован | процедура импорта `Dialog.Update` отброшена в заглушке (тип параметра) |  |  | GUI |
| Text/Mod/Controllers.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  | GUI |
| Text/Mod/Mappers.cp | заблокирован | procedure 'Formatter_WriteView' expects 2 argument(s), got 4 |  |  | GUI |
| Text/Mod/Models.cp | заблокирован | разбор: expected identifier, found '.' ('.') |  |  | GUI |
| Text/Mod/Rulers.cp | заблокирован | процедура импорта `Services.SameType` отброшена в заглушке (тип параметра) |  |  | GUI |
| Text/Mod/Setters.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  | GUI |
| Text/Mod/Views.cp | заблокирован | unknown identifier 'TextModels' in requires of StdView_InitModel2 |  |  | GUI |
| Unit_dev/Mod/BadSetup.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Cyr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Example.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Main.cp | заблокирован | процедура импорта `UnitAssert.NotNil` отброшена в заглушке (тип параметра) |  |  | GUI |
| Unit_dev/Mod/Probe.cp | проверен | 0 / 5 / 0 | 0 | 1s |  |
| Unit/Mod/Assert.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Unit/Mod/Runner.cp | тайм-аут | — |  | > 180 s | GUI |
| Web_dev/Mod64/Scale.cp | проверен | 32 / 5 / 23 | 4 | 157s |  |
| Web_dev/Mod/BenchChain.cp | проверен | 0 / 1 / 0 | 2 | 0s |  |
| Web_dev/Mod/Bench.cp | проверен | 2 / 3 / 1 | 3 | 1s |  |
| Web_dev/Mod/Chain.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/Client.cp | проверен | 11 / 4 / 95 | 3 | 167s |  |
| Web_dev/Mod/Compress.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/CompressServe.cp | проверен | 57 / 3 / 30 | 4 | 90s |  |
| Web_dev/Mod/Deflate.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/DeflateData.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/Early.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/Elm.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/Form.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/H2Cli.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/H2Client.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/H2Compress.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/H2.cp | заблокирован | процедура импорта `H.UntilCond` отброшена в заглушке (тип параметра) |  |  |  |
| Web_dev/Mod/H2Serve.cp | заблокирован | процедура импорта `Web_devH2Tls.NewPlain` отброшена в заглушке (тип параметра) |  |  |  |
| Web_dev/Mod/H2Tail.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/H2Tls.cp | заблокирован | процедура импорта `H.UntilCond` отброшена в заглушке (тип параметра) |  |  |  |
| Web_dev/Mod/H2Up.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/H3.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/H3Serve.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/H3Transport.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/Hpack.cp | проверен | 73 / 0 / 7 | 10 | 82s |  |
| Web_dev/Mod/Http.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/Json.cp | проверен | 158 / 47 / 55 | 3 | 85s |  |
| Web_dev/Mod/JsonPkg.cp | заблокирован | integer literal '9223372036854775807' is too large |  |  |  |
| Web_dev/Mod/Multipart.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/Qpack.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/Quic.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/QuicCrypto.cp | проверен | 104 / 10 / 10 | 8 | 89s |  |
| Web_dev/Mod/QuicData.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/QuicServer.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/QuicWire.cp | проверен | 5 / 2 / 10 | 1 | 4s |  |
| Web_dev/Mod/ReloadAppB.cp | проверен | 2 / 2 / 0 | 1 | 1s |  |
| Web_dev/Mod/ReloadApp.cp | проверен | 2 / 2 / 0 | 1 | 1s |  |
| Web_dev/Mod/ReloadBox.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadChain.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Web_dev/Mod/Reload.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/ReloadHalf.cp | проверен | 0 / 1 / 2 | 0 | 1s |  |
| Web_dev/Mod/ReloadMultiB.cp | проверен | 2 / 0 / 0 | 1 | 1s |  |
| Web_dev/Mod/ReloadMulti.cp | проверен | 2 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/ReloadNoClose.cp | проверен | 0 / 1 / 1 | 0 | 1s |  |
| Web_dev/Mod/ReloadRbB.cp | проверен | 1 / 2 / 0 | 1 | 0s |  |
| Web_dev/Mod/ReloadRb.cp | проверен | 1 / 2 / 0 | 1 | 0s |  |
| Web_dev/Mod/ReloadSrc.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/ReloadWsl.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Web_dev/Mod/Reply.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/Server.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/Sse.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/Transport.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/TransportH2.cp | заблокирован | процедура импорта `H.UntilCond` отброшена в заглушке (тип параметра) |  |  |  |
| Web_dev/Mod/Upload.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/WsActor.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/WsClient.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/Ws.cp | проверен | 14 / 0 / 4 | 0 | 2s |  |
| Web_dev/Mod/WsDeflateCli.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/WsDeflate.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/WsEcho.cp | проверен | 0 / 4 / 0 | 3 | 1s |  |
| Web_dev/Mod/WsServer.cp | заблокирован | конкатенация строковых констант (`"a" + "b"`) |  |  |  |
| Web_dev/Mod/WsTls.cp | тайм-аут | — |  | > 180 s |  |
| Web_dev/Mod/WtServe.cp | тайм-аут | — |  | > 180 s |  |
| Web/ModActive/Chain.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Web/ModActive/Client.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Web/ModActive/Elm.cp | заблокирован | unknown type 'Wsl' |  |  |  |
| Web/ModActive/Form.cp | заблокирован | разбор: expected identifier, found '=' ('=') |  |  |  |
| Web/ModActive/H2Client.cp | заблокирован | unknown type 'Conn' |  |  |  |
| Web/ModActive/H2.cp | заблокирован | unknown type 'Pipe' |  |  |  |
| Web/ModActive/H3.cp | заблокирован | unknown type 'Req' |  |  |  |
| Web/ModActive/H3Transport.cp | заблокирован | unknown type 'Ext' |  |  |  |
| Web/ModActive/Qpack.cp | тайм-аут | — |  | > 180 s |  |
| Web/ModActive/Quic.cp | заблокирован | procedure 'Endpoint_Add' expects 2 argument(s), got 3 |  |  |  |
| Web/ModActive/QuicCrypto.cp | заблокирован | процедура импорта `CryptoCiphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Web/ModActive/QuicServer.cp | заблокирован | unknown type 'Waiter' |  |  |  |
| Web/ModActive/QuicWire.cp | проверен | 102 / 54 / 9 | 4 | 34s |  |
| Web/ModActive/Reload.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Web/ModActive/Reply.cp | тайм-аут | — |  | > 180 s |  |
| Web/ModActive/Server.cp | заблокирован | unknown type 'Server' |  |  |  |
| Web/ModActive/Sse.cp | заблокирован | unknown type 'Beat' |  |  |  |
| Web/ModActive/Static.cp | проверен | 70 / 9 / 9 | 3 | 30s |  |
| Web/ModActive/Tls.cp | тайм-аут | — |  | > 180 s |  |
| Web/ModActive/Transport.cp | заблокирован | unknown type 'Session' |  |  |  |
| Web/ModActive/TransportH2.cp | заблокирован | процедура импорта `Kernel.TypeOf` отброшена в заглушке (тип параметра) |  |  |  |
| Web/ModActive/Upload.cp | заблокирован | процедура импорта `Kernel.TypeOf` отброшена в заглушке (тип параметра) |  |  |  |
| Web/ModActive/WsActor.cp | заблокирован | POINTER TO ARRAY: only one-dimensional arrays of basic types or pointers are supported |  |  |  |
| Web/ModActive/WsClient.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Web/ModActive/WsServer.cp | заблокирован | unknown type 'Endpoint' |  |  |  |
| Web/Mod/Deflate.cp | тайм-аут | — |  | > 180 s |  |
| Web/Mod/Hpack.cp | тайм-аут | — |  | > 180 s |  |
| Web/Mod/Http.cp | тайм-аут | — |  | > 180 s |  |
| Web/Mod/Json.cp | заблокирован | разбор: expected an expression, found 'EOF' |  |  |  |
| Web/Mod/Multipart.cp | тайм-аут | — |  | > 180 s |  |
| Web/Mod/Ws.cp | проверен | 91 / 52 / 12 | 0 | 173s |  |
| Web/Mod/WsDeflate.cp | тайм-аут | — |  | > 180 s |  |
| Win/Mod64Active/AsyncWork.cp | заблокирован | тип импорта `A.RTL_CRITICAL_SECTION` не выражен в заглушке |  |  |  |
| Win/Mod64Active/BCrypt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Console.cp | заблокирован | процедура импорта `A.WideCharToMultiByte` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64Active/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (101) |  |  |  |
| Win/Mod64Active/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Os.cp | заблокирован | процедура импорта `A.MultiByteToWideChar` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64Active/Sock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Backends.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod64/Bitmaps.cp | заблокирован | тип импорта `WinApi.HBITMAP` не выражен в заглушке |  |  | GUI |
| Win/Mod64/CFrames.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  | GUI |
| Win/Mod64/Clipboard.cp | заблокирован | тип импорта `O.STGMEDIUM` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Win/Mod64/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Win/Mod64/Console.cp | заблокирован | процедура импорта `A.WideCharToMultiByte` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Dates.cp | заблокирован | тип импорта `WinApi.SYSTEMTIME` не выражен в заглушке |  |  |  |
| Win/Mod64/Dialog.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod64/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Env.cp | заблокирован | тип импорта `WinApi.RetCommandLineToArgvW` не выражен в заглушке |  |  |  |
| Win/Mod64/Files64.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Win/Mod64/Files.cp | заблокирован | тип `ANYPTR`/`ANYREC`/`SYSTEM.PTR` не поддержан |  |  |  |
| Win/Mod64/Fonts.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gui.cp | заблокирован | разбор: expected ';', found 'INT' (141) |  |  |  |
| Win/Mod64/Init.cp | заблокирован | разбор: expected ';', found 'INT' (219) |  |  | GUI |
| Win/Mod64/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (101) |  |  |  |
| Win/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Win/Mod64/Mechanisms.cp | заблокирован | тип импорта `O.STGMEDIUM` не выражен в заглушке |  |  | GUI |
| Win/Mod64/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ntdll.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Pace.cp | заблокирован | тип импорта `WinApi.MSG` не выражен в заглушке |  |  |  |
| Win/Mod64/PackedFiles.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Win/Mod64/Pictures.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Ports.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Printers.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Rasters.cp | заблокирован | тип импорта `WinApi.HBITMAP` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Registry.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Win/Mod64/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 0s | GUI |
| Win/Mod64/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/SqlOdbc3.cp | заблокирован | процедура импорта `WinApi.MessageBoxW` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64/SqlOdbc.cp | заблокирован | процедура импорта `WinApi.MessageBoxW` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64/TabFrames.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod64/TextConv.cp | заблокирован | тип импорта `WinApi.HGLOBAL` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Trace.cp | заблокирован | процедура импорта `A.GetLastError` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64/Windows.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Backends.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod/Bitmaps.cp | заблокирован | тип импорта `WinApi.HBITMAP` не выражен в заглушке |  |  | GUI |
| Win/Mod/CFrames.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  | GUI |
| Win/Mod/Clipboard.cp | заблокирован | тип импорта `WinOle.IDataObject` не выражен в заглушке |  |  | GUI |
| Win/Mod/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Win/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Win/Mod/Console.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Win/Mod/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Dates.cp | заблокирован | тип импорта `WinApi.SYSTEMTIME` не выражен в заглушке |  |  |  |
| Win/Mod/Dialog.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Env.cp | заблокирован | тип импорта `WinApi.RetCommandLineToArgvW` не выражен в заглушке |  |  |  |
| Win/Mod/Files64.cp | заблокирован | unknown constant 'HostFiles.pathLen' |  |  |  |
| Win/Mod/Files.cp | заблокирован | unknown constant 'WinApi.INVALID_HANDLE_VALUE' |  |  |  |
| Win/Mod/Fonts.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gui.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Win/Mod/Init.cp | заблокирован | разбор: expected ';', found 'INT' (219) |  |  | GUI |
| Win/Mod/IntDialog.cp | заблокирован | тип импорта `WinApi.HMODULE` не выражен в заглушке |  |  |  |
| Win/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Win/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/Kernel.cp | заблокирован | разбор: expected ';', found 'INT' (85) |  |  |  |
| Win/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/Mechanisms.cp | заблокирован | тип импорта `WinOle.IDropSource` не выражен в заглушке |  |  | GUI |
| Win/Mod/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/PackedFiles.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Win/Mod/Pictures.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod/Ports.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod/Printers.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod/Rasters.cp | заблокирован | тип импорта `WinApi.HBITMAP` не выражен в заглушке |  |  | GUI |
| Win/Mod/Registry.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Win/Mod/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 0s | GUI |
| Win/Mod/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/SqlOdbc3.cp | заблокирован | процедура импорта `WinApi.MessageBoxW` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod/SqlOdbc.cp | заблокирован | процедура импорта `WinApi.MessageBoxW` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod/TabFrames.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod/TextConv.cp | заблокирован | тип импорта `WinApi.HGLOBAL` не выражен в заглушке |  |  | GUI |
| Win/Mod/Windows.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Xhtml/Mod/EntitySets.cp | проверен | 1 / 6 / 0 | 0 | 0s |  |
| Xhtml/Mod/Exporter.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  | GUI |
| Xhtml/Mod/StdFileWriters.cp | заблокирован | unknown type 'Tag' |  |  |  |
| Xhtml/Mod/TextTableMarkers.cp | проверен | 58 / 1 / 11 | 0 | 4s | GUI |
| Xhtml/Mod/Writers.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
