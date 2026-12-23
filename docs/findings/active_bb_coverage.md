# Покрытие active_bb модулями (диалект CP)

Сгенерировано `scripts/sweep/sweep.sh` (прогон от 2026-12-23); см. `active_bb.md`. Числа: proved / failed / unknown режима безопасности; SKIPPED — число пропущенных процедур.

| модуль | статус | безопасность: proved / failed / unknown или причина | SKIPPED | время | GUI |
|---|---|---|---|---|---|
| Actor/ModActive/Dense.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Actor/ModActive/FileJournal.cp | заблокирован | процедура импорта `CasHash.ToHex` отброшена в заглушке (тип параметра) |  |  |  |
| Actor/ModActive/Flow.cp | проверен | 155 / 38 / 65 | 0 | 19s |  |
| Actor/ModActive/Journal.cp | проверен | 103 / 11 / 55 | 1 | 41s |  |
| Actor/ModActive/KvJournal.cp | проверен | 119 / 13 / 30 | 9 | 65s |  |
| Actor/ModActive/Rx.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Actor/ModActive/Seq.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Actor/ModActive/V.cp | заблокирован | procedure 'RLock_Lock' expects 1 argument(s), got 2 |  |  |  |
| Actor/ModActive/VDebug.cp | проверен | 41 / 18 / 104 | 14 | 153s |  |
| Actor/ModActive/VDebugView.cp | проверен | 3 / 7 / 3 | 25 | 46s | GUI |
| Actor/ModActive/VGrain.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Actor/ModActive/VHash.cp | проверен | 16 / 6 / 10 | 0 | 38s |  |
| Actor/ModActive/VJournal.cp | проверен | 50 / 31 / 14 | 22 | 64s |  |
| Actor/ModActive/VNet.cp | проверен | 131 / 23 / 92 | 32 | 169s |  |
| Actor/ModActive/VNetTcp.cp | проверен | 94 / 15 / 30 | 9 | 46s |  |
| Actor/ModActive/VOs.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VOs__Lin.cp | заблокирован | процедура импорта `LinKernel.SetWorkerTrap` отброшена в заглушке (тип параметра) |  |  |  |
| Actor/ModActive/VOs__Win.cp | проверен | 9 / 1 / 4 | 5 | 0s |  |
| Actor/ModActive/VPersist.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Actor/ModActive/VRemind.cp | проверен | 7 / 13 / 13 | 49 | 8s |  |
| Actor/ModActive/VSec.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VSim.cp | проверен | 107 / 33 / 38 | 33 | 154s |  |
| Actor/ModActive/VSimNet.cp | проверен | 17 / 0 / 3 | 0 | 1s |  |
| Actor/ModActive/VStream.cp | проверен | 56 / 9 / 11 | 29 | 26s |  |
| Actor/ModActive/VTask.cp | проверен | 122 / 26 / 11 | 106 | 42s |  |
| Actor/ModActive/VTls.cp | проверен | 31 / 7 / 8 | 75 | 99s |  |
| Actor/ModActive/VWindow.cp | проверен | 33 / 32 / 27 | 1 | 75s |  |
| Actor_dev/Mod/Atomic.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/Dense.cp | проверен | 260 / 63 / 105 | 2 | 111s |  |
| Actor_dev/Mod/DenseStress.cp | проверен | 18 / 9 / 15 | 8 | 105s |  |
| Actor_dev/Mod/DenseUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/DenseUnloadCode.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Actor_dev/Mod/Flow.cp | проверен | 933 / 330 / 49 | 3 | 109s |  |
| Actor_dev/Mod/GdbProbe.cp | проверен | 29 / 11 / 33 | 0 | 8s |  |
| Actor_dev/Mod/GrainUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/GrainUnloadCode.cp | проверен | 0 / 12 / 1 | 0 | 0s |  |
| Actor_dev/Mod/LayoutProbe.cp | проверен | 2 / 3 / 103 | 82 | 133s |  |
| Actor_dev/Mod/Rx.cp | проверен | 314 / 123 / 1618 | 50 | 153s |  |
| Actor_dev/Mod/Seq.cp | проверен | 299 / 107 / 46 | 3 | 159s |  |
| Actor_dev/Mod/Swap.cp | проверен | 151 / 0 / 153 | 0 | 97s |  |
| Actor_dev/Mod/SwapArr1.cp | проверен | 278 / 5 / 1 | 0 | 4s |  |
| Actor_dev/Mod/SwapArr2.cp | проверен | 268 / 14 / 1 | 0 | 4s |  |
| Actor_dev/Mod/SwapArr3.cp | проверен | 62 / 3 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapGrid1.cp | проверен | 0 / 0 / 0 | 13 | 5s |  |
| Actor_dev/Mod/SwapGrid2.cp | проверен | 0 / 0 / 0 | 13 | 3s |  |
| Actor_dev/Mod/SwapHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK1.cp | проверен | 24 / 0 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapK2.cp | проверен | 24 / 0 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapMsg.cp | проверен | 0 / 2 / 2 | 0 | 0s |  |
| Actor_dev/Mod/SwapRx1.cp | проверен | 576 / 323 / 0 | 0 | 20s |  |
| Actor_dev/Mod/SwapRx2.cp | проверен | 576 / 323 / 0 | 0 | 18s |  |
| Actor_dev/Mod/SwapRx3.cp | проверен | 576 / 323 / 0 | 0 | 19s |  |
| Actor_dev/Mod/SwapSame.cp | проверен | 24 / 1 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSameB.cp | проверен | 36 / 2 / 0 | 0 | 1s |  |
| Actor_dev/Mod/SwapSameUse.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSeq1.cp | проверен | 110 / 24 / 0 | 0 | 69s |  |
| Actor_dev/Mod/SwapSeq2.cp | проверен | 110 / 24 / 0 | 0 | 69s |  |
| Actor_dev/Mod/SwapV1.cp | проверен | 72 / 4 / 13 | 0 | 2s |  |
| Actor_dev/Mod/SwapV2.cp | проверен | 60 / 5 / 13 | 0 | 2s |  |
| Actor_dev/Mod/ThreadsLibc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/ThreadsProbe.cp | заблокирован | unknown identifier 'Libc' in ensures of Map |  |  |  |
| Actor_dev/Mod/V.cp | проверен | 114 / 11 / 26 | 21 | 98s |  |
| Actor_dev/Mod/VAnts.cp | проверен | 446 / 38 / 618 | 0 | 154s |  |
| Actor_dev/Mod/VAntsNet.cp | проверен | 34 / 24 / 6 | 65 | 109s |  |
| Actor_dev/Mod/VAntsStress.cp | проверен | 4 / 9 / 32 | 5 | 111s |  |
| Actor_dev/Mod/VAntsTest.cp | проверен | 18 / 5 / 23 | 2 | 23s |  |
| Actor_dev/Mod/VDebug.cp | проверен | 111 / 11 / 19 | 15 | 161s | GUI |
| Actor_dev/Mod/VDebugGui.cp | проверен | 14 / 4 / 4 | 1 | 6s | GUI |
| Actor_dev/Mod/VGrain.cp | проверен | 744 / 24 / 502 | 11 | 154s |  |
| Actor_dev/Mod/VGrainLog.cp | заблокирован | user-defined function calls in specifications are not supported in this prototype (only declared specification helpers are allowed) |  |  |  |
| Actor_dev/Mod/VGrainPar.cp | проверен | 1349 / 50 / 836 | 18 | 153s |  |
| Actor_dev/Mod/VGrainStress.cp | проверен | 158 / 17 / 59 | 5 | 153s |  |
| Actor_dev/Mod/VJournal.cp | проверен | 404 / 35 / 34 | 13 | 73s |  |
| Actor_dev/Mod/VNet.cp | проверен | 136 / 10 / 22 | 9 | 50s |  |
| Actor_dev/Mod/VNetTcp.cp | проверен | 60 / 4 / 37 | 0 | 67s |  |
| Actor_dev/Mod/VNode.cp | проверен | 98 / 12 / 1 | 9 | 60s |  |
| Actor_dev/Mod/VOs.cp | проверен | 27 / 14 / 28 | 0 | 12s |  |
| Actor_dev/Mod/VPar.cp | проверен | 432 / 7 / 6 | 191 | 105s |  |
| Actor_dev/Mod/VPersist.cp | проверен | 189 / 34 / 1493 | 212 | 153s |  |
| Actor_dev/Mod/VProf.cp | заблокирован | VC: unsupported: assignment to p^ of a POINTER TO ARRAY: element types (line 158) |  |  |  |
| Actor_dev/Mod/VProfBench.cp | проверен | 29 / 0 / 0 | 3 | 2s |  |
| Actor_dev/Mod/VProfBenchOn.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Actor_dev/Mod/VProfBenchSamp.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Actor_dev/Mod/VRemind.cp | проверен | 234 / 14 / 171 | 6 | 154s |  |
| Actor_dev/Mod/VRemindStress.cp | проверен | 4 / 3 / 3 | 18 | 22s |  |
| Actor_dev/Mod/VSim.cp | проверен | 421 / 9 / 137 | 1 | 154s |  |
| Actor_dev/Mod/VSimNet.cp | проверен | 56 / 7 / 22 | 6 | 99s |  |
| Actor_dev/Mod/VStream.cp | проверен | 151 / 11 / 16 | 19 | 101s |  |
| Actor_dev/Mod/VStress.cp | проверен | 478 / 39 / 22 | 10 | 153s |  |
| Actor_dev/Mod/VStressUtil.cp | проверен | 10 / 7 / 10 | 0 | 4s |  |
| Actor_dev/Mod/VSup.cp | проверен | 222 / 13 / 69 | 1 | 74s |  |
| Actor_dev/Mod/VTask.cp | проверен | 118 / 1 / 77 | 0 | 118s |  |
| Actor_dev/Mod/VTls.cp | заблокирован | процедура импорта `Kernel.RegisterThread` отброшена в заглушке (тип параметра) |  |  |  |
| Actor_dev/Mod/VTlsData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/VWindow.cp | проверен | 350 / 19 / 19 | 11 | 114s |  |
| Actor_dev/Mod/VWorkers.cp | заблокирован | unknown identifier 'Libc' in ensures of Map |  |  |  |
| Actor_dev/Mod/ZeroProbe.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Actor_dev/Mod64/VGui.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  |  |
| Aitools/Mod/ExportBlackBox.cp | проверен | 12 / 2 / 5 | 5 | 8s | GUI |
| Aitools/Mod/ImportCp.cp | проверен | 20 / 1 / 2 | 1 | 30s | GUI |
| Async/Mod64/WinSock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Async/Mod64Active/Computon.cp | проверен | 69 / 17 / 11 | 31 | 30s |  |
| Async/Mod64Active/Mpi.cp | проверен | 16 / 9 / 1 | 10 | 155s |  |
| Async/Mod64Active/Work.cp | проверен | 5 / 0 / 1 | 5 | 1s |  |
| Async/Mod64Active/WorkLin.cp | проверен | 18 / 0 / 2 | 10 | 3s |  |
| Async/ModActive/Chan.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Async/ModActive/Event.cp | проверен | 161 / 156 / 29 | 4 | 147s |  |
| Async/ModActive/IO.cp | проверен | 13 / 2 / 10 | 0 | 20s |  |
| Async/ModActive/Once.cp | проверен | 102 / 3 / 0 | 0 | 2s |  |
| Async/ModActive/Proto.cp | проверен | 198 / 38 / 52 | 2 | 130s |  |
| Async/ModActive/Select.cp | проверен | 114 / 18 / 18 | 14 | 46s |  |
| Async/ModActive/Stm.cp | проверен | 11 / 7 / 266 | 15 | 155s |  |
| Async_dev/Mod/Channels.cp | проверен | 218 / 20 / 103 | 0 | 68s |  |
| Async_dev/Mod/CtxChan.cp | проверен | 320 / 10 / 102 | 0 | 98s |  |
| Async_dev/Mod/CtxSleep.cp | проверен | 72 / 5 / 19 | 0 | 6s |  |
| Async_dev/Mod/Events.cp | проверен | 189 / 6 / 263 | 27 | 153s |  |
| Async_dev/Mod/IO.cp | проверен | 54 / 3 / 177 | 0 | 153s |  |
| Async_dev/Mod/Poller.cp | проверен | 44 / 9 / 194 | 1 | 154s |  |
| Async_dev/Mod/Protocol.cp | проверен | 70 / 10 / 55 | 0 | 56s |  |
| Async_dev/Mod/Stm.cp | заблокирован | procedure 'PointVar_Set' expects 3 argument(s), got 2 |  |  |  |
| Async_dev/Mod64/Bench.cp | проверен | 161 / 12 / 149 | 5 | 114s |  |
| Async_dev/Mod64/Computons.cp | проверен | 114 / 4 / 53 | 3 | 81s |  |
| Async_dev/Mod64/Mpi.cp | проверен | 27 / 1 / 13 | 0 | 11s |  |
| Async_dev/Mod64/Stacks.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  |  |
| Async_dev/Mod64/Workers.cp | проверен | 7 / 0 / 17 | 3 | 111s |  |
| Async_dev/Mod64Active/WinWorkers.cp | проверен | 7 / 0 / 17 | 3 | 109s |  |
| Cas/Mod/Change.cp | проверен | 31 / 14 / 6 | 11 | 96s |  |
| Cas/Mod/Chunk.cp | проверен | 30 / 3 / 2 | 0 | 8s |  |
| Cas/Mod/Files.cp | заблокирован | процедура импорта `CasHash.ToHex` отброшена в заглушке (тип параметра) |  |  |  |
| Cas/Mod/Hash.cp | проверен | 113 / 7 / 47 | 1 | 86s |  |
| Cas/Mod/Store.cp | проверен | 68 / 2 / 20 | 0 | 5s |  |
| Cas/Mod/Tree.cp | проверен | 36 / 11 / 41 | 1 | 62s |  |
| Cas_dev/Mod/Bench.cp | проверен | 7 / 0 / 2 | 4 | 6s |  |
| Cas_dev/Mod/Change.cp | проверен | 28 / 6 / 46 | 0 | 6s |  |
| Cas_dev/Mod/Chunk.cp | проверен | 8 / 1 / 1 | 8 | 17s |  |
| Cas_dev/Mod/Hash.cp | заблокирован | процедура импорта `CasHash.ToHex` отброшена в заглушке (тип параметра) |  |  |  |
| Cas_dev/Mod/Store.cp | заблокирован | процедура импорта `CasHash.ToHex` отброшена в заглушке (тип параметра) |  |  |  |
| Cas_dev/Mod/Tree.cp | проверен | 26 / 5 / 19 | 9 | 31s |  |
| Check/Mod/CCallAlias.cp | проверен | 2 / 0 / 22 | 0 | 1s |  |
| Check/Mod/Callback64.cp | проверен | 0 / 2 / 1 | 2 | 1s |  |
| Check/Mod/Callback64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Callback64Native.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Callback64Probe.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Charts.cp | проверен | 397 / 3 / 351 | 14 | 153s | GUI |
| Check/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Check/Mod/CodeDataGap.cp | проверен | 12 / 0 / 4 | 0 | 1s |  |
| Check/Mod/Combo.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Compiler64.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Check/Mod/DialogGet.cp | проверен | 0 / 1 / 0 | 5 | 1s |  |
| Check/Mod/Elf64.cp | проверен | 0 / 2 / 0 | 1 | 1s |  |
| Check/Mod/Elf64State.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Files64.cp | проверен | 7 / 1 / 2 | 0 | 1s |  |
| Check/Mod/HeapSpy.cp | проверен | 16 / 0 / 0 | 1 | 5s | GUI |
| Check/Mod/HeapSpyAuto.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/HrKernel32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/HrTest.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/HrUser32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/InsistentActions.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Kernel2.cp | проверен | 30 / 1 / 0 | 3 | 93s |  |
| Check/Mod/Librarian.cp | проверен | 4 / 1 / 2 | 0 | 1s | GUI |
| Check/Mod/LinDrag64.cp | заблокирован | процедура импорта `GU.GetOrigin` отброшена в заглушке (тип параметра) |  |  | GUI |
| Check/Mod/LinDragAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk3.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LinGtk3Auto.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinGtk4.cp | заблокирован | тип импорта `C.cairo_surface_t` не выражен в заглушке |  |  | GUI |
| Check/Mod/LinGtk4Auto.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4Manual.cp | проверен | 1 / 0 / 1 | 0 | 1s |  |
| Check/Mod/LinGui64.cp | проверен | 2 / 1 / 6 | 1 | 20s | GUI |
| Check/Mod/LinGuiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinHeap64.cp | проверен | 4 / 1 / 0 | 6 | 1s |  |
| Check/Mod/LinMath64.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinPrinting.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Check/Mod/LinPrintingAuto.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinScroll.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Check/Mod/LinScrollAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinSignalApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinSignals.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Check/Mod/LinTextDrag.cp | проверен | 0 / 0 / 2 | 1 | 2s | GUI |
| Check/Mod/LinTextDragAuto.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LoaderBroken.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Check/Mod/LoaderDep.cp | проверен | 0 / 2 / 0 | 0 | 1s |  |
| Check/Mod/LoaderLegacy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LoaderPlugin.cp | заблокирован | процедура импорта `N.RtlLookupFunctionEntry` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/LoaderState.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Log.cp | проверен | 44 / 13 / 105 | 0 | 90s |  |
| Check/Mod/Loop.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Check/Mod/Math64.cp | проверен | 0 / 2 / 0 | 19 | 0s |  |
| Check/Mod/MaxMemory.cp | проверен | 13 / 0 / 1 | 0 | 1s |  |
| Check/Mod/MdiAuto64.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/MdiColorAuto32.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Check/Mod/MdiFramework64.cp | заблокирован | процедура импорта `A.IsWindowVisible` отброшена в заглушке (тип параметра) |  |  | GUI |
| Check/Mod/Multiline.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Check/Mod/Pe64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Pe64Dep.cp | проверен | 0 / 2 / 0 | 0 | 28s |  |
| Check/Mod/Pe64Main.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64MainGui.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64User32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResourceApi64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResources32.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/PeResources64.cp | проверен | 1 / 0 / 5 | 0 | 0s |  |
| Check/Mod/Position.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Check/Mod/RastersPng.cp | проверен | 3 / 1 / 1 | 2 | 0s | GUI |
| Check/Mod/RealFormat64.cp | проверен | 0 / 1 / 2 | 1 | 0s |  |
| Check/Mod/SandBox.cp | проверен | 2 / 1 / 1 | 2 | 1s |  |
| Check/Mod/Selectors.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/SymLinks.cp | проверен | 12 / 2 / 4 | 0 | 2s |  |
| Check/Mod/TestHr.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/TimedExecute.cp | проверен | 0 / 0 / 3 | 0 | 2s |  |
| Check/Mod/Wheeler.cp | проверен | 336 / 2 / 4 | 0 | 13s | GUI |
| Check/Mod/WinApi64.cp | заблокирован | тип импорта `A.HWND` не выражен в заглушке |  |  |  |
| Check/Mod/WinBitmapLayout64.cp | заблокирован | SIZE of this type is not supported in a constant expression |  |  |  |
| Check/Mod/WinCFrames64.cp | заблокирован | тип импорта `A.HWND` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinCFramesLayout64.cp | заблокирован | SIZE of this type is not supported in a constant expression |  |  |  |
| Check/Mod/WinClipboard64.cp | заблокирован | процедура импорта `A.UpdateWindow` отброшена в заглушке (тип параметра) |  |  | GUI |
| Check/Mod/WinClipboardConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinColor32.cp | заблокирован | тип импорта `A.HWND` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinColor64.cp | заблокирован | тип импорта `A.HWND` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinCtlLayout64.cp | заблокирован | SIZE of this type is not supported in a constant expression |  |  |  |
| Check/Mod/WinDrag64.cp | заблокирован | тип импорта `A.POINT` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinDragConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinDragProbe64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/WinExternal64.cp | проверен | 0 / 0 / 1 | 3 | 2s | GUI |
| Check/Mod/WinExternalConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinFiles64.cp | заблокирован | процедура импорта `A.GetTempPathW` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinFilesLong64.cp | заблокирован | процедура импорта `A.GetTempPathW` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinFramework64.cp | заблокирован | процедура импорта `A.SendMessageW` отброшена в заглушке (тип параметра) |  |  | GUI |
| Check/Mod/WinFrameworkAuto64.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/WinGui64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinGuiConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinHeap64.cp | проверен | 4 / 1 / 1 | 6 | 4s | GUI |
| Check/Mod/WinHeapConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinKernel64.cp | проверен | 0 / 3 / 0 | 1 | 0s |  |
| Check/Mod/WinKernel64Recovery.cp | проверен | 0 / 4 / 1 | 2 | 1s |  |
| Check/Mod/WinKernel64Recursive.cp | проверен | 0 / 2 / 0 | 0 | 1s |  |
| Check/Mod/WinLoader64.cp | заблокирован | процедура импорта `N.RtlLookupFunctionEntry` отброшена в заглушке (тип параметра) |  |  |  |
| Check/Mod/WinMMLayout64.cp | заблокирован | SIZE of this type is not supported in a constant expression |  |  |  |
| Check/Mod/WinMath64.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/WinNetLayout64.cp | заблокирован | SIZE of this type is not supported in a constant expression |  |  |  |
| Check/Mod/WinPrinting64.cp | заблокирован | тип импорта `A.DOCINFOW` не выражен в заглушке |  |  | GUI |
| Check/Mod/WinProfiler64.cp | заблокирован | тип импорта `A.CONTEXT` не выражен в заглушке |  |  |  |
| Check/Mod/WinProfilerAuto64.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Check/Mod/WinRealFormat64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinStartup64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinSubsystem64.cp | заблокирован | тип импорта `A.DEVMODEW` не выражен в заглушке |  |  |  |
| Check/Mod/WinV24Layout64.cp | заблокирован | SIZE of this type is not supported in a constant expression |  |  |  |
| Check/Mod/WindowsTitles.cp | проверен | 1 / 1 / 2 | 0 | 0s | GUI |
| Check/Mod64/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Com/Mod/Aggregate.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/Connect.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/Debug.cp | заблокирован | тип импорта `COM.GUID` не выражен в заглушке |  |  | GUI |
| Com/Mod/Enum.cp | заблокирован | тип импорта `WinOle.IEnumUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/EnumRect.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/InterfaceGen.cp | заблокирован | тип импорта `COM.GUID` не выражен в заглушке |  |  | GUI |
| Com/Mod/Koala.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/KoalaDll.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/KoalaExe.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/KoalaTst.cp | заблокирован | тип импорта `WinOle.IClassFactory` не выражен в заглушке |  |  |  |
| Com/Mod/Object.cp | заблокирован | тип импорта `WinOle.IClassFactory` не выражен в заглушке |  |  |  |
| Com/Mod/PhoneBook.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| Com/Mod/PhoneBookActiveX.cp | заблокирован | тип импорта `WinOleAut.IDispatch` не выражен в заглушке |  |  |  |
| Com/Mod/PhoneBookClient.cp | заблокирован | тип импорта `ComPhoneBook.ILookup` не выражен в заглушке |  |  |  |
| Com/Mod/Tools.cp | заблокирован | тип импорта `WinApi.PtrWSTR` не выражен в заглушке |  |  |  |
| Com/Mod/TypeLibs.cp | заблокирован | тип импорта `WinOle.BSTR` не выражен в заглушке |  |  | GUI |
| Comm/Mod/ObxStreamsClient.cp | проверен | 34 / 2 / 7 | 1 | 6s | GUI |
| Comm/Mod/ObxStreamsServer.cp | проверен | 15 / 2 / 9 | 1 | 9s | GUI |
| Comm/Mod/Streams.cp | проверен | 0 / 2 / 2 | 0 | 42s |  |
| Comm/Mod/TCP.cp | проверен | 0 / 2 / 0 | 0 | 1s |  |
| Comm/Mod/TCP__Fbsd.cp | заблокирован | тип импорта `Net.fd_set` не выражен в заглушке |  |  |  |
| Comm/Mod/TCP__Lin.cp | заблокирован | тип импорта `Net.fd_set` не выражен в заглушке |  |  |  |
| Comm/Mod/TCP__Nbsd.cp | заблокирован | тип импорта `Net.fd_set` не выражен в заглушке |  |  |  |
| Comm/Mod/TCP__Obsd.cp | заблокирован | тип импорта `Net.fd_set` не выражен в заглушке |  |  |  |
| Comm/Mod/TCP__Win.cp | заблокирован | `LEN`/`SIZE`/`BITS`/`ABS` в константном выражении |  |  |  |
| Comm/Mod/V24.cp | проверен | 0 / 10 / 0 | 5 | 2s |  |
| Comm/Mod/V24__Fbsd.cp | проверен | 54 / 19 / 17 | 1 | 5s |  |
| Comm/Mod/V24__Lin.cp | проверен | 54 / 19 / 17 | 1 | 7s |  |
| Comm/Mod/V24__Nbsd.cp | проверен | 54 / 19 / 17 | 1 | 4s |  |
| Comm/Mod/V24__Obsd.cp | проверен | 54 / 19 / 17 | 1 | 5s |  |
| Comm/Mod/V24__Win.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Comm_dev/Mod/Fixes.cp | проверен | 19 / 0 / 13 | 0 | 24s |  |
| Comm_dev/Mod/FixesLin.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Comm_dev/Mod64/Resolver.cp | проверен | 3 / 0 / 9 | 1 | 3s |  |
| Cons/Mod/Compiler.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Cons/Mod/Fonts.cp | проверен | 4 / 2 / 2 | 0 | 17s | GUI |
| Cons/Mod/Interp.cp | проверен | 1 / 2 / 6 | 4 | 20s | GUI |
| Cons/Mod/Log.cp | проверен | 11 / 2 / 3 | 2 | 11s |  |
| Cons/Mod/Windows.cp | проверен | 14 / 35 / 2 | 1 | 17s | GUI |
| Crypto/Mod/AES.cp | заблокирован | unknown constant 'Ciphers.ECB' |  |  |  |
| Crypto/Mod/ARC4.cp | проверен | 51 / 16 / 2 | 1 | 10s |  |
| Crypto/Mod/ASN1.cp | проверен | 111 / 7 / 10 | 1 | 10s |  |
| Crypto/Mod/AesNi.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/AosBIT.cp | заблокирован | тип импорта `AO.FLOAT64` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosBigNumbers.cp | заблокирован | процедура импорта `AO.TOUNSIGNED32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/AosClock.cp | проверен | 26 / 1 / 12 | 0 | 2s |  |
| Crypto/Mod/AosCommStreams.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Crypto/Mod/AosCompat.cp | заблокирован | type 'ADDRESS' shadows a predeclared identifier |  |  |  |
| Crypto/Mod/AosDates.cp | проверен | 274 / 52 / 224 | 3 | 154s |  |
| Crypto/Mod/AosFileStreams.cp | заблокирован | тип импорта `Streams.Position` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosIP.cp | проверен | 85 / 0 / 31 | 3 | 66s |  |
| Crypto/Mod/AosPipes.cp | заблокирован | тип импорта `Streams.Sender` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosRandom.cp | заблокирован | SHORT of this constant is not supported |  |  |  |
| Crypto/Mod/AosRealConversions.cp | заблокирован | тип импорта `AO.FLOAT64` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosStreams.cp | заблокирован | тип импорта `AO.SET64` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosStrings.cp | заблокирован | тип импорта `AO.FLOAT64` не выражен в заглушке |  |  |  |
| Crypto/Mod/AosTCP.cp | заблокирован | тип импорта `Streams.Connection` не выражен в заглушке |  |  |  |
| Crypto/Mod/Arch.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Crypto/Mod/Base64.cp | проверен | 138 / 26 / 44 | 0 | 18s |  |
| Crypto/Mod/Blowfish.cp | проверен | 359 / 6 / 0 | 7 | 66s |  |
| Crypto/Mod/CAST.cp | проверен | 58 / 19 / 1188 | 6 | 159s |  |
| Crypto/Mod/ChaCha20.cp | заблокирован | процедура импорта `AO.UAdd32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/Ciphers.cp | заблокирован | процедура импорта `AO.COPY` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/Cnsa.cp | проверен | 54 / 7 / 28 | 1 | 167s |  |
| Crypto/Mod/DES.cp | проверен | 230 / 6 / 40 | 4 | 100s |  |
| Crypto/Mod/DES3.cp | проверен | 2 / 0 / 0 | 6 | 0s |  |
| Crypto/Mod/DiffieHellman.cp | проверен | 14 / 2 / 0 | 2 | 26s |  |
| Crypto/Mod/EC.cp | заблокирован | процедура импорта `AO.LONG32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/ECDSA.cp | проверен | 85 / 9 / 5 | 0 | 33s |  |
| Crypto/Mod/Ed25519.cp | заблокирован | процедура импорта `AO.ULSH32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/FieldElement.cp | заблокирован | процедура импорта `AO.UBitwiseAnd64` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/Fortuna.cp | заблокирован | процедура импорта `AO.TOUNSIGNED32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/FortunaRng.cp | заблокирован | процедура импорта `AO.COPY` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/Gcm.cp | заблокирован | процедура импорта `Ni.GhRun` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/HKDF.cp | проверен | 37 / 0 / 17 | 0 | 29s |  |
| Crypto/Mod/HMAC.cp | заблокирован | procedure 'HMac_Initialize' expects 3 argument(s), got 1 |  |  |  |
| Crypto/Mod/Hashes.cp | заблокирован | процедура импорта `AO.COPY` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/IDEA.cp | проверен | 31 / 10 / 128 | 6 | 157s |  |
| Crypto/Mod/KeccakF1600.cp | проверен | 167 / 4 / 7 | 7 | 76s |  |
| Crypto/Mod/KeccakSponge.cp | заблокирован | procedure 'Instance_Initialize' expects 3 argument(s), got 1 |  |  |  |
| Crypto/Mod/LMS.cp | проверен | 339 / 31 / 119 | 16 | 153s |  |
| Crypto/Mod/MD5.cp | проверен | 38 / 2 / 66 | 3 | 46s |  |
| Crypto/Mod/MLDSA.cp | проверен | 215 / 50 / 13 | 32 | 153s |  |
| Crypto/Mod/MLKEM.cp | проверен | 85 / 40 / 60 | 23 | 153s |  |
| Crypto/Mod/ModExp.cp | проверен | 5 / 2 / 2 | 4 | 24s |  |
| Crypto/Mod/MontAsm.cp | проверен | 9 / 7 / 0 | 3 | 1s |  |
| Crypto/Mod/OcspFetch.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Crypto/Mod/OsRandom.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/OsRandom__Lin.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Crypto/Mod/OsRandom__Win.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/PKCS1.cp | заблокирован | процедура импорта `AO.LogHex` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/PKCS8.cp | заблокирован | процедура импорта `Ciphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/PSS.cp | заблокирован | field CryptoRSA.Key^.modulus has an unsupported type: unknown type 'Number' |  |  |  |
| Crypto/Mod/Primes.cp | заблокирован | процедура импорта `B.ModWord` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/RSA.cp | заблокирован | процедура импорта `AO.TOSIGNED32` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/SHA1.cp | проверен | 0 / 16 / 117 | 3 | 156s |  |
| Crypto/Mod/SHA256.cp | заблокирован | процедура импорта `AO.SHORTHIGH64Raw` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/SHA3.cp | проверен | 6 / 3 / 1 | 3 | 0s |  |
| Crypto/Mod/SHA384.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/SHA512.cp | заблокирован | процедура импорта `AO.ULSH64` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/SLHDSA.cp | проверен | 348 / 51 / 157 | 27 | 153s |  |
| Crypto/Mod/Sha512Sse.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Crypto/Mod/SigState.cp | проверен | 112 / 20 / 9 | 2 | 27s |  |
| Crypto/Mod/TCPServices.cp | заблокирован | unknown type 'NewAgent' |  |  |  |
| Crypto/Mod/TLS.cp | заблокирован | unknown type 'TicketKey' |  |  |  |
| Crypto/Mod/TLSPush.cp | заблокирован | тип импорта `Streams.Receiver` не выражен в заглушке |  |  |  |
| Crypto/Mod/TLSStream.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Crypto/Mod/Utils.cp | заблокирован | процедура импорта `AO.LogHex` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto/Mod/X25519.cp | проверен | 105 / 5 / 54 | 0 | 167s |  |
| Crypto/Mod/X509.cp | заблокирован | тип импорта `Streams.Sender` не выражен в заглушке |  |  |  |
| Crypto/Mod/XMSS.cp | проверен | 385 / 25 / 164 | 19 | 153s |  |
| Crypto/Mod64/Arch.cp | проверен | 0 / 1 / 0 | 2 | 2s |  |
| Crypto_dev/Mod/Arch.cp | проверен | 32 / 3 / 27 | 4 | 64s |  |
| Crypto_dev/Mod/BigNumbers.cp | заблокирован | тип импорта `Streams.StringWriter` не выражен в заглушке |  |  |  |
| Crypto_dev/Mod/ChaCha20.cp | проверен | 31 / 4 / 13 | 3 | 3s |  |
| Crypto_dev/Mod/Ciphers.cp | заблокирован | процедура импорта `CryptoCiphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/Cnsa.cp | заблокирован | процедура импорта `CryptoCiphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/DH.cp | проверен | 24 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/EC.cp | проверен | 101 / 4 / 61 | 1 | 16s |  |
| Crypto_dev/Mod/ECDSA.cp | проверен | 72 / 5 / 70 | 2 | 11s |  |
| Crypto_dev/Mod/Ed25519.cp | проверен | 7 / 4 / 10 | 2 | 1s |  |
| Crypto_dev/Mod/Gcm.cp | заблокирован | процедура импорта `CryptoCiphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/HKDF.cp | проверен | 6 / 2 / 1 | 4 | 1s |  |
| Crypto_dev/Mod/HMAC.cp | проверен | 108 / 4 / 10 | 2 | 9s |  |
| Crypto_dev/Mod/Hashes.cp | проверен | 103 / 3 / 46 | 0 | 7s |  |
| Crypto_dev/Mod/HeapHist.cp | проверен | 13 / 5 / 5 | 4 | 26s |  |
| Crypto_dev/Mod/Hosts.cp | проверен | 48 / 33 / 5 | 1 | 55s |  |
| Crypto_dev/Mod/LMS.cp | проверен | 100 / 21 / 232 | 5 | 164s |  |
| Crypto_dev/Mod/LMSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSA.cp | проверен | 78 / 10 / 115 | 16 | 170s |  |
| Crypto_dev/Mod/MLDSACerts.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSAData.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/MLKEM.cp | проверен | 43 / 7 / 51 | 11 | 162s |  |
| Crypto_dev/Mod/MLKEMData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/O35.cp | проверен | 13 / 5 / 37 | 6 | 166s |  |
| Crypto_dev/Mod/O35Data.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/Ocsp.cp | проверен | 10 / 1 / 5 | 6 | 134s |  |
| Crypto_dev/Mod/OcspAia.cp | проверен | 46 / 4 / 10 | 8 | 163s |  |
| Crypto_dev/Mod/OcspAiaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OcspData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OsRandom.cp | проверен | 26 / 2 / 3 | 0 | 34s |  |
| Crypto_dev/Mod/PKCS1.cp | заблокирован | процедура импорта `Primes.NewPrime` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/PKCS8.cp | проверен | 26 / 9 / 8 | 19 | 9s |  |
| Crypto_dev/Mod/PKCS8Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/PRF.cp | проверен | 28 / 2 / 2 | 1 | 3s |  |
| Crypto_dev/Mod/PSS.cp | заблокирован | процедура импорта `CryptoRSA.PubKey` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/RSA.cp | заблокирован | процедура импорта `CryptoPrimes.NewPrime` отброшена в заглушке (тип параметра) |  |  |  |
| Crypto_dev/Mod/SHA512.cp | проверен | 69 / 3 / 12 | 2 | 33s |  |
| Crypto_dev/Mod/SLHDSA.cp | проверен | 26 / 9 / 39 | 22 | 75s |  |
| Crypto_dev/Mod/SLHDSAData.cp | проверен | 0 / 0 / 0 | 0 | 12s |  |
| Crypto_dev/Mod/SlhCerts.cp | проверен | 137 / 11 / 309 | 1 | 169s |  |
| Crypto_dev/Mod/TLS.cp | проверен | 33 / 2 / 7 | 0 | 37s |  |
| Crypto_dev/Mod/TLS13.cp | проверен | 135 / 2 / 4 | 0 | 30s |  |
| Crypto_dev/Mod/TLS13Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TLSServer.cp | проверен | 2 / 0 / 2 | 1 | 33s |  |
| Crypto_dev/Mod/TLSWeb.cp | проверен | 33 / 4 / 10 | 3 | 69s |  |
| Crypto_dev/Mod/Timing.cp | проверен | 29 / 1 / 9 | 0 | 17s |  |
| Crypto_dev/Mod/TlsMem.cp | проверен | 8 / 3 / 19 | 4 | 78s |  |
| Crypto_dev/Mod/TlsMlDsa.cp | проверен | 6 / 2 / 7 | 11 | 149s |  |
| Crypto_dev/Mod/TlsMlDsaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TlsPush.cp | проверен | 64 / 5 / 222 | 13 | 154s |  |
| Crypto_dev/Mod/TlsResume.cp | проверен | 35 / 6 / 135 | 42 | 154s |  |
| Crypto_dev/Mod/TlsSlh.cp | проверен | 2 / 1 / 2 | 8 | 34s |  |
| Crypto_dev/Mod/X25519.cp | проверен | 65 / 3 / 5 | 0 | 28s |  |
| Crypto_dev/Mod/X509.cp | заблокирован | тип импорта `Streams.StringReader` не выражен в заглушке |  |  |  |
| Crypto_dev/Mod/X509Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Modern.cp | проверен | 7 / 0 / 10 | 0 | 2s |  |
| Crypto_dev/Mod/X509ModernData.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/X509Slh.cp | проверен | 56 / 9 / 22 | 2 | 58s |  |
| Crypto_dev/Mod/X509SlhData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/XMSS.cp | проверен | 290 / 29 / 178 | 8 | 150s |  |
| Crypto_dev/Mod/XMSSData.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Ctl/Mod/ADODB.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/Access9.cp | заблокирован | VC: unknown type 'CtlT.Variant' |  |  |  |
| Ctl/Mod/C.cp | заблокирован | unknown constant 'WinOle.GUID_NULL' |  |  |  |
| Ctl/Mod/DAO36.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/Excel9.cp | тайм-аут | — |  | > 600 s |  |
| Ctl/Mod/Graph9.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/MSForms.cp | заблокирован | тип импорта `CtlT.IUnknown` не выражен в заглушке |  |  |  |
| Ctl/Mod/Office.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/OfficeBinder.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/Outlook9.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/PowerPoint9.cp | заблокирован | VC: unknown type 'CtlT.Variant' |  |  |  |
| Ctl/Mod/StdType.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/T.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Ctl/Mod/VBIDE.cp | заблокирован | тип импорта `CtlT.Variant` не выражен в заглушке |  |  |  |
| Ctl/Mod/Word9.cp | тайм-аут | — |  | > 600 s |  |
| Demo/Mod64/ExternalVariable.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Demo/Mod64/FixCFloatWin.cp | проверен | 12 / 1 / 6 | 3 | 1s |  |
| Demo/Mod64/FixCFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/FixCFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/MD5.cp | проверен | 18 / 4 / 70 | 2 | 65s | GUI |
| Demo/Mod64/Parameters.cp | проверен | 12 / 1 / 2 | 0 | 2s | GUI |
| Demo/ModActive/Ants.cp | проверен | 64 / 25 / 402 | 46 | 163s | GUI |
| Demo/ModActive/Barber.cp | проверен | 141 / 7 / 6 | 0 | 6s |  |
| Demo/ModActive/Boring.cp | проверен | 23 / 1 / 7 | 0 | 3s |  |
| Demo/ModActive/Buffer.cp | проверен | 80 / 4 / 5 | 0 | 3s |  |
| Demo/ModActive/Group.cp | проверен | 24 / 5 / 7 | 0 | 2s |  |
| Demo/ModActive/ModuleMonitor.cp | проверен | 106 / 4 / 9 | 0 | 5s |  |
| Demo/ModActive/Philo.cp | проверен | 40 / 3 / 9 | 0 | 4s |  |
| Demo/ModActive/PingPong.cp | проверен | 17 / 2 / 7 | 0 | 7s |  |
| Demo/ModActive/Pipeline.cp | проверен | 52 / 4 / 14 | 0 | 14s |  |
| Demo/ModActive/ReaderWriter.cp | проверен | 58 / 7 / 13 | 0 | 5s |  |
| Demo/ModActive/SelectTimeout.cp | проверен | 25 / 0 / 3 | 0 | 1s |  |
| Demo/ModActive/Sieve.cp | проверен | 20 / 2 / 8 | 0 | 4s |  |
| Demo/ModActive/Support.cp | проверен | 0 / 0 / 3 | 0 | 1s |  |
| Demo/ModActive/WorkerPool.cp | проверен | 37 / 2 / 8 | 0 | 9s |  |
| Demo_dev/Mod/Examples.cp | проверен | 6 / 0 / 3 | 0 | 3s |  |
| Demo_dev/Mod/Gui.cp | проверен | 91 / 7 / 12 | 0 | 8s |  |
| Dev/Mod/AlienTool.cp | проверен | 5 / 1 / 1 | 2 | 6s | GUI |
| Dev/Mod/Analyzer.cp | проверен | 53 / 8 / 44 | 48 | 146s | GUI |
| Dev/Mod/BootLinker.cp | проверен | 11 / 7 / 10 | 3 | 40s |  |
| Dev/Mod/Browser.cp | проверен | 32 / 12 / 5 | 52 | 127s | GUI |
| Dev/Mod/CPB.cp | проверен | 136 / 49 / 252 | 50 | 153s |  |
| Dev/Mod/CPC486.cp | проверен | 87 / 30 / 12 | 84 | 104s |  |
| Dev/Mod/CPCamd64.cp | проверен | 163 / 47 / 361 | 88 | 153s |  |
| Dev/Mod/CPE.cp | проверен | 105 / 88 / 242 | 37 | 153s |  |
| Dev/Mod/CPH.cp | проверен | 27 / 7 / 6 | 11 | 35s |  |
| Dev/Mod/CPL486.cp | проверен | 76 / 37 / 218 | 45 | 154s |  |
| Dev/Mod/CPLamd64.cp | проверен | 43 / 31 / 58 | 51 | 153s |  |
| Dev/Mod/CPM.cp | проверен | 103 / 91 / 221 | 19 | 166s | GUI |
| Dev/Mod/CPP.cp | проверен | 56 / 10 / 84 | 27 | 153s |  |
| Dev/Mod/CPS.cp | проверен | 3 / 0 / 3 | 3 | 9s |  |
| Dev/Mod/CPT.cp | проверен | 58 / 16 / 6 | 46 | 159s |  |
| Dev/Mod/CPUnwind.cp | проверен | 28 / 9 / 3 | 0 | 15s |  |
| Dev/Mod/CPV486.cp | проверен | 26 / 12 / 65 | 49 | 154s |  |
| Dev/Mod/CPVamd64.cp | проверен | 26 / 12 / 66 | 51 | 155s |  |
| Dev/Mod/Chmod__Fbsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Lin.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Dev/Mod/Chmod__Nbsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Chmod__Obsd.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Dev/Mod/Cmds.cp | проверен | 26 / 2 / 2 | 5 | 58s | GUI |
| Dev/Mod/Commanders.cp | проверен | 26 / 2 / 18 | 72 | 132s | GUI |
| Dev/Mod/Compiler.cp | проверен | 1 / 1 / 1 | 27 | 97s | GUI |
| Dev/Mod/Compiler64.cp | проверен | 1 / 1 / 1 | 27 | 97s | GUI |
| Dev/Mod/Debug.cp | заблокирован | LEN of this operand is not supported in a constant expression |  |  | GUI |
| Dev/Mod/Decoder386.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Dev/Mod/Dependencies.cp | проверен | 67 / 8 / 70 | 115 | 153s | GUI |
| Dev/Mod/HeapSpy.cp | заблокирован | the first argument of INC must be a variable |  |  | GUI |
| Dev/Mod/Inspector.cp | проверен | 11 / 1 / 0 | 24 | 10s | GUI |
| Dev/Mod/Librarian.cp | проверен | 6 / 2 / 2 | 3 | 1s |  |
| Dev/Mod/LinkChk.cp | заблокирован | only pointers to records are supported (Oberon-07 pointer base types are records) |  |  | GUI |
| Dev/Mod/Linker.cp | проверен | 53 / 33 / 38 | 31 | 154s |  |
| Dev/Mod/Linker1.cp | заблокирован | процедура импорта `Load64.VariableAddress` отброшена в заглушке (тип параметра) |  |  |  |
| Dev/Mod/LnkBase.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Dev/Mod/LnkLoad.cp | заблокирован | тип импорта `LB.STRING` не выражен в заглушке |  |  |  |
| Dev/Mod/LnkLoad64.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Dev/Mod/LnkResources.cp | заблокирован | процедура импорта `LB.Get4` отброшена в заглушке (тип параметра) |  |  |  |
| Dev/Mod/LnkWriteElf.cp | заблокирован | тип импорта `LB.STRING` не выражен в заглушке |  |  |  |
| Dev/Mod/LnkWriteElf64.cp | заблокирован | процедура импорта `LB.AddName` отброшена в заглушке (тип параметра) |  |  |  |
| Dev/Mod/LnkWriteElfStatic.cp | заблокирован | тип импорта `LB.STRING` не выражен в заглушке |  |  |  |
| Dev/Mod/LnkWritePe.cp | заблокирован | процедура импорта `LB.AddDllName` отброшена в заглушке (тип параметра) |  |  |  |
| Dev/Mod/Markers.cp | проверен | 55 / 10 / 32 | 57 | 116s | GUI |
| Dev/Mod/ModMap.cp | проверен | 12 / 1 / 11 | 2 | 2s |  |
| Dev/Mod/MsgSpy.cp | проверен | 2 / 2 / 0 | 254 | 93s | GUI |
| Dev/Mod/Packer.cp | проверен | 17 / 4 / 9 | 10 | 128s | GUI |
| Dev/Mod/Profiler.cp | проверен | 37 / 26 / 8 | 14 | 125s | GUI |
| Dev/Mod/Profiler__Lin.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Dev/Mod/Profiler__Win.cp | заблокирован | тип импорта `WinApi.CONTEXT` не выражен в заглушке |  |  |  |
| Dev/Mod/RBrowser.cp | проверен | 20 / 10 / 32 | 16 | 114s | GUI |
| Dev/Mod/References.cp | проверен | 6 / 3 / 17 | 6 | 86s | GUI |
| Dev/Mod/Search.cp | заблокирован | LEN of this operand is not supported in a constant expression |  |  | GUI |
| Dev/Mod/Selectors.cp | проверен | 256 / 5 / 19 | 41 | 124s | GUI |
| Dev/Mod/SubTool.cp | проверен | 1 / 0 / 6 | 4 | 10s | GUI |
| Dev/Mod64/Compiler.cp | проверен | 0 / 0 / 0 | 0 | 0s | GUI |
| Dev/Mod64/HeapSpy.cp | заблокирован | the first argument of INC must be a variable |  |  | GUI |
| Dev/Mod64/Profiler__Win.cp | заблокирован | тип импорта `A.HANDLE` не выражен в заглушке |  |  |  |
| Dev_dev/Mod/CCallVar.cp | проверен | 6 / 17 / 0 | 0 | 0s |  |
| Dev_dev/Mod/CFloat.cp | проверен | 0 / 0 / 0 | 8 | 1s |  |
| Dev_dev/Mod/Odc.cp | проверен | 149 / 33 / 62 | 28 | 154s | GUI |
| Dev_dev/Mod/OdcStdTest.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Dev_dev/Mod/OdcTest.cp | проверен | 98 / 2 / 121 | 8 | 153s | GUI |
| Dev_dev/Mod/OpenArr.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  |  |
| Dev_dev/Mod/ProfLin.cp | проверен | 24 / 3 / 17 | 9 | 74s |  |
| Dev_dev/Mod/ProfLinBench.cp | проверен | 5 / 0 / 15 | 1 | 89s |  |
| Dev_dev/Mod/ProfMap.cp | проверен | 5 / 0 / 2 | 0 | 5s |  |
| Dev_dev/Mod/PtrInit.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Dev_dev/Mod/PushInt.cp | проверен | 0 / 1 / 1 | 4 | 1s |  |
| Dev_dev/Mod/Select.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Mod64/CFloatWin.cp | проверен | 0 / 0 / 0 | 5 | 0s |  |
| Dev_dev/Mod64/CFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Mod64/CFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Reject/TasksCtxCopy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksCtxVar.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Dev_dev/Reject/TasksExclusiveCall.cp | проверен | 1 / 1 / 0 | 0 | 0s |  |
| Fbsd/Mod/Backends.cp | заблокирован | тип импорта `Gdk.GdkEventKey` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/Clipboard.cp | заблокирован | процедура импорта `Gtk.gtk_clipboard_get` отброшена в заглушке (тип параметра) |  |  | GUI |
| Fbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Fbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Fbsd/Mod/Dates.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Fbsd/Mod/Dialog.cp | заблокирован | unknown constant 'GLib.G_DIR_SEPARATOR' |  |  | GUI |
| Fbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 1s |  |
| Fbsd/Mod/Files.cp | заблокирован | field FbsdLibc.stat_t.st_mtim has an unsupported type: unknown type 'timespec_t' |  |  |  |
| Fbsd/Mod/Fonts.cp | заблокирован | тип импорта `Pango.PangoFontDescription` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Util.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Fbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 3s |  |
| Fbsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Init.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 13s |  |
| Fbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Fbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Kernel.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Fbsd/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Fbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Fbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/PackedFiles.cp | проверен | 92 / 34 / 28 | 17 | 71s |  |
| Fbsd/Mod/Ports.cp | заблокирован | тип импорта `Gdk.GdkPixmap` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/RastersPng.cp | заблокирован | тип импорта `Gdk.GdkPixbuf` не выражен в заглушке |  |  | GUI |
| Fbsd/Mod/Registry.cp | проверен | 3 / 0 / 1 | 13 | 11s |  |
| Fbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fig/Mod/Basic.cp | проверен | 267 / 26 / 192 | 58 | 153s | GUI |
| Fig/Mod/Cmds.cp | проверен | 71 / 3 / 11 | 16 | 57s | GUI |
| Fig/Mod/Models.cp | заблокирован | calls through procedure variables or fields are not supported |  |  | GUI |
| Fig/Mod/Points.cp | проверен | 69 / 6 / 2 | 21 | 21s | GUI |
| Fig/Mod/Views.cp | проверен | 103 / 4 / 35 | 90 | 146s | GUI |
| Form/Mod/Cmds.cp | проверен | 57 / 5 / 39 | 13 | 153s | GUI |
| Form/Mod/Controllers.cp | проверен | 116 / 27 / 90 | 50 | 154s | GUI |
| Form/Mod/Gen.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Form/Mod/Models.cp | проверен | 55 / 12 / 17 | 28 | 110s | GUI |
| Form/Mod/Views.cp | проверен | 62 / 7 / 11 | 27 | 12s | GUI |
| Gl3d/Mod/Audio.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/AudioSynth.cp | проверен | 7 / 5 / 0 | 9 | 3s |  |
| Gl3d/Mod/Bench.cp | заблокирован | процедура импорта `Glx.BindBuffer` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/Mod/City0.cp | заблокирован | процедура импорта `Glx.GenVertexArrays` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/Mod/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Glf.cp | заблокирован | процедура импорта `Glx.Uniform1fR` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/Mod/Glx.cp | проверен | 0 / 23 / 6 | 1 | 3s |  |
| Gl3d/Mod/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/Sdl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Test.cp | заблокирован | процедура импорта `Glx.UseProgram` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/Mod/Win.cp | проверен | 40 / 24 / 15 | 7 | 20s |  |
| Gl3d/ModActive/City0Gui.cp | проверен | 3 / 1 / 12 | 10 | 100s |  |
| Gl3d/ModActive/Sky.cp | заблокирован | процедура импорта `Glx.GetUniformLocation` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/ModActive/Traffic.cp | заблокирован | процедура импорта `Glx.GenVertexArrays` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/ModActive/TrafficGui.cp | проверен | 0 / 0 / 0 | 22 | 42s |  |
| Gl3d/ModWin/Audio.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Gl3d/ModWin/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/Glf.cp | заблокирован | процедура импорта `Glx.Uniform1fR` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/ModWin/Glx.cp | заблокирован | процедура импорта `WinApi.wglGetProcAddress` отброшена в заглушке (тип параметра) |  |  |  |
| Gl3d/ModWin/Mem.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/ModWin/Sdl.cp | заблокирован | тип импорта `WinApi.HMODULE` не выражен в заглушке |  |  |  |
| Gl3d/ModWin/Win.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Gl3d_dev/Mod/Audio.cp | проверен | 3 / 1 / 0 | 18 | 0s |  |
| Gl3d_dev/ModActive/Traffic.cp | проверен | 27 / 1 / 48 | 1 | 157s |  |
| Gl3d_dev/ModWin/Win.cp | заблокирован | процедура импорта `Win.Scancode` отброшена в заглушке (тип параметра) |  |  |  |
| Iface/Mod/Ifaces.cp | проверен | 18 / 2 / 4 | 0 | 22s |  |
| Json/Mod/Api.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Json/Mod/Base.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Json/Mod/Bench.cp | проверен | 9 / 1 / 5 | 3 | 3s |  |
| Json/Mod/Dom.cp | проверен | 40 / 6 / 117 | 17 | 65s |  |
| Json/Mod/Examples.cp | проверен | 16 / 2 / 6 | 9 | 82s |  |
| Json/Mod/Native.cp | проверен | 28 / 17 / 12 | 13 | 100s |  |
| Json/Mod/Test.cp | проверен | 9 / 1 / 5 | 3 | 2s |  |
| Json/Mod/TestDispatch.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Json/Mod/Write.cp | проверен | 91 / 25 / 9 | 24 | 8s |  |
| Kprobe_dev/Mod/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/B.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Db.cp | проверен | 123 / 178 / 18 | 20 | 113s |  |
| Kv/ModActive/Fault.cp | проверен | 189 / 40 / 27 | 0 | 74s |  |
| Kv/ModActive/Lin.cp | проверен | 12 / 5 / 2 | 2 | 1s |  |
| Kv/ModActive/Pages.cp | проверен | 186 / 35 / 28 | 0 | 154s |  |
| Kv/ModActive/Store.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Tree.cp | проверен | 139 / 42 / 359 | 25 | 153s |  |
| Kv_dev/Mod/Basic.cp | проверен | 55 / 4 / 44 | 6 | 9s |  |
| Kv_dev/Mod/Bench.cp | проверен | 59 / 4 / 34 | 0 | 51s |  |
| Kv_dev/Mod/Crash.cp | проверен | 19 / 1 / 27 | 2 | 66s |  |
| Kv_dev/Mod/Model.cp | заблокирован | procedure 'Model_Key' expects 2 argument(s), got 1 |  |  |  |
| Kv_dev/Mod/Tasks.cp | проверен | 41 / 7 / 36 | 6 | 18s |  |
| Kv_dev/Mod/Tree.cp | проверен | 0 / 1 / 154 | 3 | 175s |  |
| Lin/Mod/Backends.cp | заблокирован | тип импорта `Gtk.GtkWindow` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Clipboard.cp | заблокирован | тип импорта `GLib.PString` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Lin/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Lin/Mod/Dates.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Lin/Mod/Dialog.cp | заблокирован | unknown constant 'GLib.G_DIR_SEPARATOR' |  |  | GUI |
| Lin/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 0s |  |
| Lin/Mod/Fenv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/FileDrops.cp | заблокирован | тип импорта `Gtk.GtkWidget` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Files.cp | заблокирован | процедура импорта `Libc.__xstat` отброшена в заглушке (тип параметра) |  |  |  |
| Lin/Mod/Files64.cp | заблокирован | процедура импорта `Libc.__xstat64` отброшена в заглушке (тип параметра) |  |  |  |
| Lin/Mod/Fonts.cp | заблокирован | тип импорта `Pango.PangoFontDescription` не выражен в заглушке |  |  | GUI |
| Lin/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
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
| Lin/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 17s |  |
| Lin/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Lin/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Kernel.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Lin/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Lin/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Lin/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/PackedFiles.cp | проверен | 92 / 34 / 28 | 17 | 76s |  |
| Lin/Mod/Ports.cp | заблокирован | тип импорта `Gtk.GtkDrawingArea` не выражен в заглушке |  |  | GUI |
| Lin/Mod/PrintPorts.cp | заблокирован | тип импорта `C.cairo_t` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Printers.cp | заблокирован | тип импорта `C.cairo_surface_t` не выражен в заглушке |  |  | GUI |
| Lin/Mod/RastersPng.cp | заблокирован | тип импорта `Gdk.GdkPixbuf` не выражен в заглушке |  |  | GUI |
| Lin/Mod/Registry.cp | проверен | 4 / 0 / 1 | 13 | 12s |  |
| Lin/Mod/Rt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Backends.cp | заблокирован | тип импорта `Gtk.GtkWindow` не выражен в заглушке |  |  | GUI |
| Lin/Mod64/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Files.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Lin/Mod64/Files64.cp | проверен | 145 / 35 / 21 | 40 | 72s |  |
| Lin/Mod64/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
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
| Lin/Mod64Active/Kernel.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Lin/Mod64Active/Os.cp | заблокирован | процедура импорта `Net.htons` отброшена в заглушке (тип параметра) |  |  |  |
| Lin/ModActive/Console.cp | проверен | 55 / 29 / 10 | 12 | 14s |  |
| Lin/ModActive/Init.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Lin/ModActive/Kernel.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Lin/ModActive/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/ModActive/Os.cp | заблокирован | процедура импорта `Libc.__xstat64` отброшена в заглушке (тип параметра) |  |  |  |
| Lin/ModActive/Pace.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  |  |
| Lin/ModActive/Threads.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin_dev/Mod/Files.cp | проверен | 29 / 2 / 13 | 9 | 3s |  |
| Lin_dev/Mod/ForeignNew.cp | проверен | 11 / 0 / 0 | 3 | 1s |  |
| Lin_dev/Mod/TrapChain.cp | проверен | 0 / 12 / 0 | 1 | 4s |  |
| Lin_dev/Mod/WaylandProbe.cp | проверен | 0 / 0 / 1 | 4 | 1s | GUI |
| Mdi/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Mdi/Mod/Init.cp | проверен | 0 / 0 / 0 | 2 | 1s |  |
| Mdi/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Mdi/Mod/Menus.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Mdi/Mod/ShowHook.cp | заблокирован | процедура импорта `WinDialog.ShowOleStatus` отброшена в заглушке (тип параметра) |  |  | GUI |
| Mdi/Mod64/Config.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Mdi/Mod64/Init.cp | проверен | 0 / 0 / 0 | 2 | 1s |  |
| Mdi/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Mdi/Mod64/Menus.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Mdi/Mod64/ShowHook.cp | заблокирован | процедура импорта `WinApi.SetWindowTextW` отброшена в заглушке (тип параметра) |  |  | GUI |
| Nbsd/Mod/Backends.cp | заблокирован | тип импорта `Gdk.GdkEventKey` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/Clipboard.cp | заблокирован | процедура импорта `Gtk.gtk_clipboard_get` отброшена в заглушке (тип параметра) |  |  | GUI |
| Nbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Nbsd/Mod/Dates.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Nbsd/Mod/Dialog.cp | заблокирован | unknown constant 'GLib.G_DIR_SEPARATOR' |  |  | GUI |
| Nbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 0s |  |
| Nbsd/Mod/Files.cp | заблокирован | field NbsdLibc.stat_t.st_mtim has an unsupported type: unknown type 'timespec_t' |  |  |  |
| Nbsd/Mod/Files64.cp | заблокирован | field NbsdLibc.stat_t.st_mtim has an unsupported type: unknown type 'timespec_t' |  |  |  |
| Nbsd/Mod/Fonts.cp | заблокирован | тип импорта `Pango.PangoFontDescription` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Util.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Nbsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 3s |  |
| Nbsd/Mod/Init.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 13s |  |
| Nbsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Nbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 1s |  |
| Nbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Kernel.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Nbsd/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Nbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Nbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/PackedFiles.cp | проверен | 92 / 34 / 28 | 17 | 77s |  |
| Nbsd/Mod/Ports.cp | заблокирован | тип импорта `Gdk.GdkPixmap` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/RastersPng.cp | заблокирован | тип импорта `Gdk.GdkPixbuf` не выражен в заглушке |  |  | GUI |
| Nbsd/Mod/Registry.cp | проверен | 3 / 0 / 1 | 13 | 11s |  |
| Nbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Backends.cp | заблокирован | тип импорта `Gdk.GdkEventKey` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/Clipboard.cp | заблокирован | процедура импорта `Gtk.gtk_clipboard_get` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Console.cp | проверен | 0 / 0 / 0 | 7 | 0s |  |
| Obsd/Mod/Dates.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Obsd/Mod/Dialog.cp | заблокирован | unknown constant 'GLib.G_DIR_SEPARATOR' |  |  | GUI |
| Obsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Env.cp | проверен | 11 / 2 / 1 | 3 | 1s |  |
| Obsd/Mod/Files.cp | заблокирован | field ObsdLibc.stat_t.st_mtim has an unsupported type: unknown type 'timespec_t' |  |  |  |
| Obsd/Mod/Files64.cp | заблокирован | field ObsdLibc.stat_t.st_mtim has an unsupported type: unknown type 'timespec_t' |  |  |  |
| Obsd/Mod/Fonts.cp | заблокирован | тип импорта `Pango.PangoFontDescription` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Util.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| Obsd/Mod/Gui.cp | проверен | 27 / 4 / 7 | 5 | 3s |  |
| Obsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Init.cp | заблокирован | тип импорта `GLib.gpointer` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 14s |  |
| Obsd/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Kernel.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Obsd/Mod/Lang.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Obsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Obsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/PackedFiles.cp | проверен | 92 / 34 / 28 | 17 | 71s |  |
| Obsd/Mod/Ports.cp | заблокирован | тип импорта `Gdk.GdkPixmap` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/RastersPng.cp | заблокирован | тип импорта `Gdk.GdkPixbuf` не выражен в заглушке |  |  | GUI |
| Obsd/Mod/Registry.cp | проверен | 3 / 0 / 1 | 13 | 12s |  |
| Obsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obx/Mod/Actions.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Address0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Address1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Address2.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Obx/Mod/Ascii.cp | проверен | 42 / 11 / 8 | 3 | 31s | GUI |
| Obx/Mod/BlackBox.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Obx/Mod/Buttons.cp | проверен | 131 / 2 / 49 | 25 | 154s | GUI |
| Obx/Mod/Calc.cp | проверен | 99 / 27 / 373 | 36 | 154s | GUI |
| Obx/Mod/Caps.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Cas0.cp | заблокирован | процедура импорта `CasHash.ToHex` отброшена в заглушке (тип параметра) |  |  |  |
| Obx/Mod/Cas1.cp | проверен | 7 / 1 / 1 | 3 | 0s |  |
| Obx/Mod/Cas2.cp | проверен | 14 / 5 / 18 | 0 | 3s |  |
| Obx/Mod/Comparables.cp | проверен | 0 / 0 / 20 | 0 | 1s |  |
| Obx/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/ContIter.cp | проверен | 5 / 0 / 1 | 0 | 1s | GUI |
| Obx/Mod/ControlShifter.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Controls.cp | проверен | 76 / 3 / 0 | 1 | 6s | GUI |
| Obx/Mod/Conv.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Count0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Count1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/Ctrls.cp | проверен | 46 / 5 / 38 | 43 | 116s | GUI |
| Obx/Mod/Cubes.cp | проверен | 359 / 3 / 4 | 1 | 119s | GUI |
| Obx/Mod/Db.cp | проверен | 7 / 0 / 1 | 2 | 8s | GUI |
| Obx/Mod/Dialog.cp | проверен | 4 / 8 / 9 | 0 | 40s |  |
| Obx/Mod/Fact.cp | проверен | 13 / 1 / 14 | 1 | 16s | GUI |
| Obx/Mod/FileTree.cp | проверен | 5 / 1 / 9 | 3 | 37s | GUI |
| Obx/Mod/FldCtrls.cp | проверен | 313 / 9 / 814 | 26 | 153s | GUI |
| Obx/Mod/Graphs.cp | проверен | 199 / 5 / 15 | 26 | 53s | GUI |
| Obx/Mod/Hello0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Hello1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/LabelLister.cp | проверен | 4 / 0 / 3 | 0 | 4s | GUI |
| Obx/Mod/Lines.cp | проверен | 69 / 12 / 4 | 38 | 98s | GUI |
| Obx/Mod/Links.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Lookup0.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Obx/Mod/Lookup1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/MMerge.cp | проверен | 0 / 0 / 0 | 6 | 32s | GUI |
| Obx/Mod/Omosi.cp | проверен | 152 / 34 / 116 | 47 | 154s | GUI |
| Obx/Mod/Open0.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Obx/Mod/Open1.cp | проверен | 0 / 0 / 0 | 3 | 7s | GUI |
| Obx/Mod/Orders.cp | проверен | 53 / 15 / 28 | 4 | 87s | GUI |
| Obx/Mod/PDBRep0.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep1.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/PDBRep2.cp | проверен | 0 / 0 / 0 | 2 | 1s | GUI |
| Obx/Mod/PDBRep3.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/PDBRep4.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Obx/Mod/ParCmd.cp | проверен | 0 / 0 / 0 | 3 | 0s | GUI |
| Obx/Mod/Patterns.cp | проверен | 125 / 1 / 8 | 0 | 5s | GUI |
| Obx/Mod/PhoneDB.cp | проверен | 10 / 1 / 2 | 0 | 0s |  |
| Obx/Mod/PhoneUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/PhoneUI1.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Pi.cp | проверен | 2 / 0 / 6 | 0 | 2s |  |
| Obx/Mod/Points.cp | проверен | 215 / 26 / 19 | 0 | 6s |  |
| Obx/Mod/Printables.cp | проверен | 0 / 0 / 8 | 0 | 0s |  |
| Obx/Mod/Random.cp | проверен | 3 / 1 / 0 | 0 | 0s |  |
| Obx/Mod/RatCalc.cp | заблокирован | procedure 'Scanner_ConnectTo' expects 4 argument(s), got 2 |  |  | GUI |
| Obx/Mod/Sample.cp | проверен | 3 / 3 / 0 | 0 | 0s |  |
| Obx/Mod/Scroll.cp | проверен | 1659 / 9 / 56 | 0 | 97s | GUI |
| Obx/Mod/Stores.cp | проверен | 55 / 4 / 17 | 0 | 8s |  |
| Obx/Mod/Sun.cp | проверен | 63 / 29 / 0 | 6 | 4s |  |
| Obx/Mod/TabViews.cp | заблокирован | процедура импорта `ObxCalc.New` отброшена в заглушке (тип параметра) |  |  | GUI |
| Obx/Mod/Tabs.cp | проверен | 3 / 2 / 6 | 1 | 3s | GUI |
| Obx/Mod/Tickers.cp | проверен | 182 / 7 / 58 | 0 | 57s | GUI |
| Obx/Mod/Trap.cp | проверен | 0 / 0 / 2 | 0 | 0s | GUI |
| Obx/Mod/Twins.cp | проверен | 731 / 43 / 173 | 0 | 153s | GUI |
| Obx/Mod/UnitConv.cp | проверен | 0 / 3 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views0.cp | проверен | 0 / 1 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views1.cp | проверен | 44 / 1 / 0 | 0 | 2s | GUI |
| Obx/Mod/Views10.cp | проверен | 284 / 4 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views11.cp | проверен | 294 / 5 / 0 | 0 | 9s | GUI |
| Obx/Mod/Views12.cp | проверен | 321 / 8 / 1 | 0 | 11s | GUI |
| Obx/Mod/Views13.cp | проверен | 86 / 10 / 1 | 23 | 3s | GUI |
| Obx/Mod/Views14.cp | проверен | 176 / 12 / 2 | 3 | 12s | GUI |
| Obx/Mod/Views2.cp | проверен | 154 / 1 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views3.cp | проверен | 176 / 1 / 0 | 0 | 7s | GUI |
| Obx/Mod/Views4.cp | проверен | 253 / 1 / 0 | 0 | 13s | GUI |
| Obx/Mod/Views5.cp | проверен | 541 / 5 / 444 | 0 | 154s | GUI |
| Obx/Mod/Views6.cp | проверен | 611 / 5 / 541 | 0 | 153s | GUI |
| Obx/Mod/Visitor.cp | проверен | 20 / 11 / 0 | 0 | 3s |  |
| Obx/Mod/Wrappers.cp | проверен | 94 / 3 / 0 | 1 | 20s | GUI |
| Obx/Mod64Active/Actor12.cp | проверен | 13 / 5 / 5 | 0 | 6s |  |
| Obx/Mod64Active/Actor13.cp | проверен | 35 / 1 / 4 | 0 | 2s |  |
| Obx/Mod64Active/Actor14.cp | проверен | 130 / 11 / 5 | 0 | 5s |  |
| Obx/Mod64Active/Actor15.cp | проверен | 50 / 9 / 44 | 25 | 36s |  |
| Obx/Mod64Active/Actor16.cp | проверен | 542 / 204 / 1454 | 278 | 155s |  |
| Obx/Mod64Active/Ants.cp | проверен | 21 / 6 / 378 | 46 | 159s |  |
| Obx/Mod64Active/AntsNode.cp | проверен | 46 / 17 / 36 | 20 | 168s |  |
| Obx/Mod64Active/AntsView.cp | проверен | 117 / 17 / 37 | 14 | 153s | GUI |
| Obx/Mod64Active/Bank0.cp | проверен | 8 / 0 / 7 | 0 | 1s |  |
| Obx/Mod64Active/Bank1.cp | проверен | 39 / 11 / 3 | 0 | 4s |  |
| Obx/Mod64Active/Bank2.cp | проверен | 43 / 7 / 18 | 0 | 3s |  |
| Obx/Mod64Active/Bank3.cp | проверен | 30 / 4 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Bank4.cp | проверен | 6 / 0 / 0 | 5 | 0s |  |
| Obx/Mod64Active/Bank5.cp | проверен | 54 / 2 / 15 | 0 | 12s |  |
| Obx/Mod64Active/Bank6.cp | проверен | 19 / 0 / 12 | 0 | 10s |  |
| Obx/Mod64Active/BankCtx.cp | проверен | 89 / 4 / 6 | 0 | 4s |  |
| Obx/Mod64Active/BufCtx.cp | проверен | 315 / 7 / 28 | 0 | 18s |  |
| Obx/Mod64Active/Chan0.cp | проверен | 14 / 2 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Chan1.cp | проверен | 20 / 2 / 6 | 0 | 2s |  |
| Obx/Mod64Active/Chan2.cp | проверен | 5 / 2 / 8 | 0 | 2s |  |
| Obx/Mod64Active/City.cp | проверен | 2 / 15 / 1059 | 157 | 170s |  |
| Obx/Mod64Active/CityMap.cp | проверен | 78 / 58 / 215 | 2 | 170s |  |
| Obx/Mod64Active/CityView.cp | проверен | 120 / 5 / 17 | 4 | 39s | GUI |
| Obx/Mod64Active/Computon.cp | проверен | 11 / 1 / 3 | 0 | 1s |  |
| Obx/Mod64Active/DownChan.cp | проверен | 50 / 0 / 9 | 0 | 5s |  |
| Obx/Mod64Active/DownCtx.cp | проверен | 90 / 1 / 10 | 0 | 4s |  |
| Obx/Mod64Active/Event0.cp | проверен | 37 / 2 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Event1.cp | проверен | 92 / 17 / 14 | 0 | 14s |  |
| Obx/Mod64Active/Event2.cp | проверен | 44 / 5 / 12 | 0 | 6s |  |
| Obx/Mod64Active/Event3.cp | проверен | 53 / 4 / 6 | 0 | 4s |  |
| Obx/Mod64Active/Event4.cp | проверен | 29 / 1 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Event5.cp | проверен | 108 / 26 / 16 | 1 | 56s |  |
| Obx/Mod64Active/File.cp | проверен | 6 / 3 / 0 | 4 | 0s |  |
| Obx/Mod64Active/Kv0.cp | проверен | 0 / 1 / 2 | 2 | 1s |  |
| Obx/Mod64Active/Kv1.cp | проверен | 32 / 8 / 33 | 2 | 118s |  |
| Obx/Mod64Active/Kv2.cp | проверен | 0 / 0 / 3 | 4 | 0s |  |
| Obx/Mod64Active/Life.cp | проверен | 80 / 45 / 5 | 50 | 123s |  |
| Obx/Mod64Active/LifeView.cp | проверен | 130 / 0 / 11 | 4 | 63s | GUI |
| Obx/Mod64Active/Once.cp | проверен | 0 / 1 / 2 | 0 | 1s |  |
| Obx/Mod64Active/PipeCtx.cp | проверен | 54 / 2 / 13 | 0 | 7s |  |
| Obx/Mod64Active/Proto0.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Restart.cp | проверен | 8 / 1 / 5 | 1 | 3s |  |
| Obx/Mod64Active/Select0.cp | проверен | 11 / 0 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Stm0.cp | проверен | 5 / 0 / 0 | 3 | 0s |  |
| Obx/Mod64Active/Stm1.cp | проверен | 0 / 0 / 2 | 3 | 0s |  |
| Obx/Mod64Active/Stm2.cp | проверен | 4 / 0 / 2 | 4 | 1s |  |
| Obx/Mod64Active/Tasks0.cp | проверен | 3 / 1 / 1 | 0 | 1s |  |
| Obx/Mod64Active/Tasks1.cp | проверен | 2 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks2.cp | проверен | 120 / 7 / 6 | 0 | 3s |  |
| Obx/Mod64Active/Tasks3.cp | проверен | 15 / 0 / 3 | 0 | 1s |  |
| Obx/Mod64Active/Tasks4.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod64Active/Traffic.cp | проверен | 21 / 17 / 650 | 62 | 154s |  |
| Obx/Mod64Active/TrafficBld.cp | проверен | 39 / 14 / 119 | 0 | 68s |  |
| Obx/Mod64Active/TrafficBus.cp | проверен | 20 / 18 / 0 | 3 | 2s |  |
| Obx/Mod64Active/TrafficCity.cp | проверен | 27 / 34 / 206 | 21 | 153s |  |
| Obx/Mod64Active/TrafficDem.cp | проверен | 31 / 16 / 37 | 1 | 42s |  |
| Obx/Mod64Active/TrafficLc.cp | проверен | 16 / 17 / 0 | 1 | 31s |  |
| Obx/Mod64Active/TrafficMap.cp | проверен | 98 / 30 / 443 | 4 | 156s |  |
| Obx/Mod64Active/TrafficPed.cp | проверен | 123 / 114 / 25 | 7 | 106s |  |
| Obx/Mod64Active/TrafficView.cp | проверен | 117 / 0 / 10 | 4 | 39s | GUI |
| Obx/Mod64Active/WebApp.cp | проверен | 31 / 7 / 36 | 1 | 6s |  |
| Obx/Mod64Active/WebElm.cp | проверен | 228 / 7 / 9 | 1 | 9s |  |
| Obx/Mod64Active/WebForm.cp | проверен | 37 / 0 / 2 | 0 | 7s |  |
| Obx/Mod64Active/WebFormWin.cp | проверен | 50 / 17 / 10 | 13 | 61s | GUI |
| Obx/Mod64Active/WebMulti.cp | проверен | 79 / 3 / 5 | 2 | 10s |  |
| Obx/Mod64Active/Work0.cp | проверен | 0 / 0 / 2 | 1 | 0s |  |
| Obx_dev/Mod/Ifaces.cp | проверен | 17 / 10 / 3 | 0 | 1s |  |
| Obx_dev/Mod/IfacesUnload.cp | проверен | 1 / 0 / 2 | 0 | 1s |  |
| Obx_dev/Mod/Sun.cp | проверен | 0 / 2 / 0 | 11 | 1s |  |
| Obx_dev/Mod/Visitor.cp | проверен | 27 / 14 / 1 | 0 | 2s |  |
| Obx_dev/Mod64/Ants.cp | проверен | 9 / 0 / 66 | 30 | 154s |  |
| Obx_dev/Mod64/AntsGui.cp | проверен | 3 / 0 / 1 | 7 | 2s |  |
| Obx_dev/Mod64/City.cp | проверен | 1 / 8 / 18 | 22 | 102s |  |
| Obx_dev/Mod64/CityFile.cp | проверен | 0 / 0 / 5 | 0 | 0s |  |
| Obx_dev/Mod64/CityGui.cp | проверен | 0 / 0 / 3 | 3 | 3s |  |
| Obx_dev/Mod64/CityMap.cp | проверен | 19 / 4 / 46 | 19 | 156s |  |
| Obx_dev/Mod64/CitySnap.cp | проверен | 32 / 42 / 28 | 6 | 153s |  |
| Obx_dev/Mod64/Events.cp | проверен | 9 / 0 / 0 | 0 | 1s |  |
| Obx_dev/Mod64/Life.cp | проверен | 24 / 5 / 29 | 15 | 137s |  |
| Obx_dev/Mod64/LifeFile.cp | проверен | 3 / 0 / 3 | 0 | 3s |  |
| Obx_dev/Mod64/LifeGui.cp | проверен | 0 / 0 / 1 | 2 | 1s |  |
| Obx_dev/Mod64/LifeNet.cp | проверен | 6 / 3 / 0 | 9 | 42s |  |
| Obx_dev/Mod64/LifeSnap.cp | проверен | 3 / 2 / 0 | 4 | 74s |  |
| Obx_dev/Mod64/Traffic.cp | проверен | 53 / 3 / 55 | 45 | 155s |  |
| Obx_dev/Mod64/TrafficCity.cp | проверен | 10 / 2 / 20 | 6 | 56s |  |
| Obx_dev/Mod64/TrafficCityFile.cp | проверен | 0 / 0 / 6 | 0 | 0s |  |
| Obx_dev/Mod64/TrafficGui.cp | проверен | 0 / 0 / 1 | 2 | 1s |  |
| Obx_dev/Mod64/TrafficTransit.cp | проверен | 36 / 1 / 24 | 17 | 68s |  |
| Obx_dev/Mod64/WebApp.cp | проверен | 11 / 5 / 19 | 3 | 170s |  |
| Obx_dev/Mod64/WebElm.cp | проверен | 42 / 8 / 41 | 3 | 153s |  |
| Obx_dev/Mod64/WebForm.cp | проверен | 3 / 4 / 84 | 5 | 155s |  |
| Obx_dev/Mod64/WebFormWin.cp | проверен | 23 / 1 / 24 | 0 | 21s | GUI |
| Obx_dev/Mod64/WebMulti.cp | проверен | 3 / 4 / 84 | 5 | 154s |  |
| Ole/Mod/Client.cp | заблокирован | unknown constant 'WinOle.OLEMISC_RECOMPOSEONRESIZE' |  |  | GUI |
| Ole/Mod/Data.cp | заблокирован | тип импорта `WinOle.STGMEDIUM` не выражен в заглушке |  |  | GUI |
| Ole/Mod/Server.cp | заблокирован | unknown constant 'WinOle.OLEMISC_RECOMPOSEONRESIZE' |  |  | GUI |
| Ole/Mod/Storage.cp | заблокирован | тип импорта `WinOle.ILockBytes` не выражен в заглушке |  |  | GUI |
| Ole/Mod/Views.cp | заблокирован | тип импорта `COM.GUID` не выражен в заглушке |  |  | GUI |
| Ole/Mod/Windows.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Paket/Mod/Controller.cp | заблокирован | процедура импорта `PaketFeed.DownloadFeed` отброшена в заглушке (тип параметра) |  |  | GUI |
| Paket/Mod/Decode.cp | проверен | 2 / 0 / 1 | 2 | 14s | GUI |
| Paket/Mod/Feed.cp | проверен | 4 / 0 / 2 | 0 | 1s |  |
| Paket/Mod/Files.cp | проверен | 6 / 1 / 3 | 3 | 11s | GUI |
| Paket/Mod/Http.cp | проверен | 117 / 7 / 4 | 7 | 57s | GUI |
| Paket/Mod/Model.cp | проверен | 9 / 5 / 2 | 1 | 3s |  |
| Paket/Mod/Reader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Paket/Mod/View.cp | проверен | 6 / 1 / 1 | 3 | 59s | GUI |
| Raft/ModActive/Core.cp | проверен | 165 / 51 / 476 | 29 | 153s |  |
| Raft/ModActive/KvStorage.cp | проверен | 75 / 23 / 214 | 1 | 168s |  |
| Raft/ModActive/Sm.cp | проверен | 32 / 14 / 4 | 5 | 2s |  |
| Raft/ModActive/Storage.cp | проверен | 63 / 11 / 7 | 0 | 8s |  |
| Raft/ModActive/VLog.cp | проверен | 124 / 35 / 42 | 7 | 116s |  |
| Raft/ModActive/VMembers.cp | проверен | 72 / 21 / 328 | 17 | 163s |  |
| Raft/ModActive/VNode.cp | проверен | 200 / 35 / 115 | 32 | 153s |  |
| Raft/ModActive/VNodeTcp.cp | проверен | 180 / 29 / 66 | 34 | 120s |  |
| Raft/ModActive/VStore.cp | проверен | 447 / 19 / 48 | 0 | 128s |  |
| Raft_dev/Mod/Bench.cp | проверен | 19 / 5 / 7 | 7 | 90s |  |
| Raft_dev/Mod/Sim.cp | проверен | 166 / 27 / 175 | 117 | 153s |  |
| Raft_dev/Mod/VMembers.cp | проверен | 35 / 2 / 140 | 11 | 153s |  |
| Raft_dev/Mod/VNet.cp | проверен | 16 / 12 / 1 | 12 | 25s |  |
| Raft_dev/Mod/VNode.cp | проверен | 385 / 15 / 5 | 24 | 136s |  |
| Raft_dev/Mod/VNodeTcp.cp | проверен | 70 / 21 / 12 | 78 | 144s |  |
| Raft_dev/Mod/VPort.cp | проверен | 304 / 14 / 11 | 22 | 150s |  |
| Raft_dev/Mod/VSim.cp | проверен | 404 / 22 / 12 | 44 | 161s |  |
| Robust/Mod64Active/Parallel.cp | проверен | 6 / 3 / 2 | 0 | 1s |  |
| Robust_dev/Mod64/Client.cp | проверен | 32 / 4 / 5 | 0 | 4s |  |
| Robust_dev/Mod64/Parallel.cp | проверен | 10 / 0 / 10 | 0 | 3s |  |
| Sql/Mod/Browser.cp | проверен | 1 / 1 / 0 | 4 | 2s | GUI |
| Sql/Mod/Controls.cp | проверен | 179 / 18 / 183 | 153 | 153s | GUI |
| Sql/Mod/DB.cp | проверен | 102 / 35 / 17 | 80 | 126s |  |
| Sql/Mod/Drivers.cp | проверен | 22 / 4 / 3 | 0 | 5s |  |
| Sql/Mod/ObxDB.cp | проверен | 42 / 10 / 19 | 0 | 7s |  |
| Sql/Mod/ObxExt.cp | проверен | 1 / 4 / 12 | 0 | 1s |  |
| Sql/Mod/ObxGen.cp | проверен | 50 / 9 / 24 | 0 | 80s | GUI |
| Sql/Mod/ObxInit.cp | проверен | 42 / 0 / 0 | 0 | 1s |  |
| Sql/Mod/ObxNets.cp | проверен | 72 / 5 / 16 | 0 | 42s |  |
| Sql/Mod/ObxTab.cp | проверен | 15 / 0 / 3 | 2 | 6s | GUI |
| Sql/Mod/ObxUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Sql/Mod/ObxViews.cp | проверен | 26 / 16 / 18 | 42 | 127s | GUI |
| Std/Mod/Api.cp | проверен | 23 / 3 / 14 | 9 | 137s | GUI |
| Std/Mod/CFrames.cp | проверен | 19 / 8 / 0 | 0 | 3s | GUI |
| Std/Mod/Clocks.cp | проверен | 59 / 3 / 45 | 2 | 51s | GUI |
| Std/Mod/Cmds.cp | проверен | 72 / 6 / 219 | 44 | 153s | GUI |
| Std/Mod/Coder.cp | проверен | 14 / 3 / 14 | 37 | 157s | GUI |
| Std/Mod/ColorDialog.cp | проверен | 45 / 19 / 0 | 25 | 53s | GUI |
| Std/Mod/Config.cp | заблокирован | процедура импорта `StdGrids.NewDivider` отброшена в заглушке (тип параметра) |  |  | GUI |
| Std/Mod/Debug.cp | заблокирован | LEN of this operand is not supported in a constant expression |  |  | GUI |
| Std/Mod/Dialog.cp | проверен | 116 / 25 / 45 | 8 | 154s | GUI |
| Std/Mod/Documents.cp | проверен | 118 / 19 / 851 | 203 | 153s | GUI |
| Std/Mod/FilesBrowser.cp | проверен | 176 / 15 / 86 | 142 | 154s | GUI |
| Std/Mod/Folds.cp | проверен | 11 / 6 / 17 | 86 | 122s | GUI |
| Std/Mod/Grids.cp | заблокирован | calls through procedure variables or fields are not supported |  |  | GUI |
| Std/Mod/Headers.cp | проверен | 225 / 12 / 12 | 23 | 142s | GUI |
| Std/Mod/Inflate.cp | проверен | 252 / 14 / 14 | 15 | 22s |  |
| Std/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Std/Mod/Links.cp | заблокирован | VC: unsupported: assignment to p^ of a POINTER TO ARRAY from a non-array (line 113) |  |  | GUI |
| Std/Mod/Loader.cp | проверен | 47 / 5 / 18 | 12 | 66s |  |
| Std/Mod/Log.cp | проверен | 2 / 2 / 22 | 28 | 43s | GUI |
| Std/Mod/MenuTool.cp | проверен | 7 / 2 / 7 | 9 | 40s | GUI |
| Std/Mod/Menus.cp | проверен | 40 / 16 / 16 | 163 | 146s | GUI |
| Std/Mod/Pictures.cp | проверен | 295 / 8 / 2 | 5 | 29s | GUI |
| Std/Mod/Rasters.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  | GUI |
| Std/Mod/RastersPng.cp | проверен | 88 / 15 / 18 | 5 | 137s | GUI |
| Std/Mod/Registry.cp | проверен | 8 / 0 / 0 | 0 | 1s |  |
| Std/Mod/Scrollbars.cp | проверен | 174 / 51 / 160 | 48 | 166s | GUI |
| Std/Mod/Scrollers.cp | проверен | 256 / 23 / 359 | 90 | 153s | GUI |
| Std/Mod/Stamps.cp | проверен | 16 / 7 / 34 | 63 | 157s | GUI |
| Std/Mod/StdCFrames.cp | проверен | 39 / 3 / 517 | 14209 | 154s | GUI |
| Std/Mod/TabFrames.cp | проверен | 275 / 56 / 65 | 56 | 153s | GUI |
| Std/Mod/TabViews.cp | проверен | 119 / 13 / 5 | 80 | 125s | GUI |
| Std/Mod/Tables.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| Std/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 11 | 7s | GUI |
| Std/Mod/Tiles.cp | заблокирован | процедура импорта `StdGrids.AppendDivTile` отброшена в заглушке (тип параметра) |  |  | GUI |
| Std/Mod/ViewSizer.cp | проверен | 0 / 4 / 2 | 7 | 3s | GUI |
| Std/Mod/Windows.cp | проверен | 24 / 4 / 246 | 300 | 154s | GUI |
| Std/Mod64/Loader.cp | проверен | 47 / 5 / 18 | 12 | 35s |  |
| System/Mod/Console.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| System/Mod/Containers.cp | проверен | 284 / 3 / 6 | 104 | 112s | GUI |
| System/Mod/Controllers.cp | проверен | 35 / 1 / 15 | 63 | 97s | GUI |
| System/Mod/Controls.cp | проверен | 32 / 10 / 114 | 59333 | 154s | GUI |
| System/Mod/Converters.cp | проверен | 18 / 1 / 4 | 1 | 16s |  |
| System/Mod/Dates.cp | проверен | 42 / 26 / 1 | 0 | 23s |  |
| System/Mod/Dialog.cp | заблокирован | SYSTEM.ADR is not allowed in specifications (only GET/SIZE/VAL are supported) |  |  | GUI |
| System/Mod/Documents.cp | проверен | 118 / 22 / 759 | 127 | 154s | GUI |
| System/Mod/Files.cp | проверен | 3 / 0 / 0 | 0 | 0s |  |
| System/Mod/Files64.cp | проверен | 3 / 0 / 0 | 0 | 0s |  |
| System/Mod/Fonts.cp | проверен | 5 / 0 / 0 | 0 | 0s |  |
| System/Mod/In.cp | проверен | 2 / 1 / 0 | 3 | 1s | GUI |
| System/Mod/Int64.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| System/Mod/Integers.cp | заблокирован | open arrays are only allowed as formal parameter types |  |  |  |
| System/Mod/Kernel.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| System/Mod/Librarian.cp | проверен | 6 / 1 / 3 | 2 | 1s |  |
| System/Mod/Log.cp | проверен | 18 / 0 / 0 | 1 | 1s |  |
| System/Mod/Loop.cp | проверен | 1 / 1 / 9 | 0 | 37s |  |
| System/Mod/Math.cp | проверен | 13 / 0 / 1 | 9 | 0s |  |
| System/Mod/Mechanisms.cp | заблокирован | open arrays of open arrays (ARRAY OF ARRAY OF T) are not supported |  |  | GUI |
| System/Mod/Meta.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| System/Mod/Models.cp | проверен | 78 / 0 / 32 | 2 | 8s | GUI |
| System/Mod/Ports.cp | проверен | 150 / 94 / 33 | 1 | 9s | GUI |
| System/Mod/Printers.cp | проверен | 13 / 0 / 0 | 0 | 1s | GUI |
| System/Mod/Printing.cp | проверен | 15 / 3 / 15 | 6 | 18s | GUI |
| System/Mod/Properties.cp | проверен | 49 / 9 / 1 | 6 | 12s | GUI |
| System/Mod/SMath.cp | проверен | 13 / 0 / 1 | 7 | 0s |  |
| System/Mod/Sequencers.cp | проверен | 11 / 1 / 3 | 0 | 13s |  |
| System/Mod/Services.cp | проверен | 178 / 12 / 210 | 22 | 60s |  |
| System/Mod/Stores.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| System/Mod/Stores64.cp | проверен | 20 / 29 / 12 | 31 | 8s |  |
| System/Mod/Strings.cp | проверен | 137 / 18 / 538 | 5 | 154s |  |
| System/Mod/Utf.cp | проверен | 35 / 1 / 1 | 1 | 2s |  |
| System/Mod/Views.cp | проверен | 86 / 19 / 412 | 96 | 153s | GUI |
| System/Mod/Windows.cp | проверен | 303 / 33 / 217 | 185 | 153s | GUI |
| System/Mod64/Int64.cp | проверен | 0 / 1 / 0 | 0 | 1s |  |
| System/Mod64/Kernel.cp | заблокирован | the first argument of INC must be a variable |  |  |  |
| System/Mod64/Kernel64.cp | проверен | 0 / 1 / 0 | 5 | 6s |  |
| System/Mod64/Math.cp | проверен | 15 / 1 / 1 | 9 | 1s |  |
| System/Mod64/Stores64.cp | проверен | 20 / 29 / 12 | 31 | 8s |  |
| System/Mod64Active/Kernel.cp | заблокирован | the first argument of INC must be a variable |  |  |  |
| System/Mod64Active/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| System/ModActive/Kernel.cp | заблокирован | тип импорта `COM.IUnknown` не выражен в заглушке |  |  |  |
| System/ModActive/Os.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Poller.cp | проверен | 2 / 0 / 0 | 2 | 0s |  |
| System/ModActive/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Tasks.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  | GUI |
| System_dev/Mod/ActionTrap.cp | проверен | 3 / 3 / 6 | 0 | 1s |  |
| System_dev/Mod/Basic.cp | проверен | 29 / 1 / 0 | 0 | 4s |  |
| System_dev/Mod/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod/Clock.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/Co.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  |  |
| System_dev/Mod/CoTests.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/GcBench.cp | проверен | 54 / 4 / 52 | 0 | 103s |  |
| System_dev/Mod/GcMany.cp | проверен | 24 / 4 / 9 | 9 | 6s |  |
| System_dev/Mod/GcStack.cp | заблокирован | процедура импорта `Kernel.StackOf` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/GcStacks.cp | проверен | 33 / 1 / 14 | 0 | 5s |  |
| System_dev/Mod/Heap.cp | проверен | 14 / 1 / 2 | 1 | 1s |  |
| System_dev/Mod/Hooks.cp | проверен | 13 / 1 / 4 | 5 | 15s |  |
| System_dev/Mod/InHeap.cp | проверен | 71 / 11 / 13 | 0 | 10s |  |
| System_dev/Mod/Int64.cp | проверен | 0 / 2 / 0 | 5 | 0s |  |
| System_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Perf.cp | проверен | 6 / 1 / 6 | 0 | 3s |  |
| System_dev/Mod/PinCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinFree.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Pins.cp | проверен | 61 / 0 / 44 | 0 | 39s |  |
| System_dev/Mod/Pump.cp | проверен | 0 / 1 / 1 | 0 | 1s |  |
| System_dev/Mod/Regs.cp | проверен | 12 / 1 / 0 | 0 | 0s |  |
| System_dev/Mod/Support.cp | проверен | 11 / 3 / 0 | 0 | 8s |  |
| System_dev/Mod/Tasks.cp | проверен | 218 / 28 / 179 | 3 | 154s |  |
| System_dev/Mod/ThreadBench.cp | заблокирован | процедура импорта `Kernel.RegisterThread` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/ThreadHeap.cp | заблокирован | процедура импорта `Kernel.RegisterThread` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod/Tomb.cp | проверен | 2 / 0 / 3 | 5 | 2s |  |
| System_dev/Mod/TombCode.cp | проверен | 1 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/TombHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Trap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/TrapStack.cp | проверен | 0 / 2 / 1 | 3 | 0s |  |
| System_dev/Mod/TryTrap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/UnloadGuard.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/UnloadGuardCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod/WorkerThread.cp | заблокирован | процедура импорта `LinKernel.SetWorkerTrap` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod64/Bench.cp | проверен | 192 / 19 / 71 | 0 | 43s |  |
| System_dev/Mod64/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod64/Clock.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod64/Co.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  |  |
| System_dev/Mod64/SchedTrap.cp | проверен | 24 / 6 / 3 | 1 | 4s |  |
| System_dev/Mod64/StackDirs.cp | заблокирован | тип импорта `Kernel.Stack` не выражен в заглушке |  |  |  |
| System_dev/Mod64/TasksObj.cp | проверен | 415 / 18 / 627 | 96 | 153s |  |
| System_dev/Mod64/TasksSim.cp | проверен | 159 / 17 / 53 | 61 | 153s | GUI |
| System_dev/Mod64/Unload.cp | проверен | 11 / 2 / 9 | 3 | 94s | GUI |
| System_dev/Mod64/UnloadCode.cp | проверен | 11 / 2 / 0 | 0 | 1s |  |
| System_dev/Mod64Active/ThreadRegBench.cp | проверен | 11 / 0 / 2 | 0 | 4s |  |
| System_dev/Mod64Active/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod64Active/WinTasks.cp | заблокирован | процедура импорта `Kernel.AllocStack` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/Mod64Active/WinThreadHeap.cp | заблокирован | процедура импорта `Kernel.RegisterThread` отброшена в заглушке (тип параметра) |  |  |  |
| System_dev/ModActive/Os.cp | проверен | 13 / 14 / 25 | 8 | 13s |  |
| System_dev/ModActive/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/ModWin/WinPace.cp | заблокирован | тип импорта `WinApi.MSG` не выражен в заглушке |  |  |  |
| Text/Mod/Cmds.cp | проверен | 38 / 11 / 19 | 52 | 146s | GUI |
| Text/Mod/Controllers.cp | проверен | 46 / 30 / 262 | 93 | 153s | GUI |
| Text/Mod/Mappers.cp | заблокирован | procedure 'Formatter_WriteView' expects 2 argument(s), got 4 |  |  | GUI |
| Text/Mod/Models.cp | заблокирован | calls through procedure variables or fields are not supported |  |  | GUI |
| Text/Mod/Rulers.cp | проверен | 187 / 71 / 264 | 107 | 153s | GUI |
| Text/Mod/Setters.cp | заблокирован | this expression is not a constant expression |  |  | GUI |
| Text/Mod/Views.cp | проверен | 96 / 21 / 104 | 103 | 154s | GUI |
| Unit/Mod/Assert.cp | проверен | 188 / 13 / 93 | 1 | 28s |  |
| Unit/Mod/Runner.cp | проверен | 77 / 32 / 34 | 10 | 153s | GUI |
| Unit_dev/Mod/BadSetup.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Cyr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Example.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Unit_dev/Mod/Main.cp | проверен | 5 / 1 / 0 | 2 | 1s | GUI |
| Unit_dev/Mod/Probe.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Web/Mod/Deflate.cp | проверен | 70 / 10 / 217 | 29 | 153s |  |
| Web/Mod/Hpack.cp | проверен | 18 / 34 / 472 | 8 | 154s |  |
| Web/Mod/Http.cp | проверен | 30 / 17 / 269 | 10 | 153s |  |
| Web/Mod/Json.cp | проверен | 65 / 30 / 143 | 2 | 156s |  |
| Web/Mod/Multipart.cp | проверен | 39 / 10 / 40 | 4 | 153s |  |
| Web/Mod/Ws.cp | проверен | 85 / 52 / 18 | 0 | 154s |  |
| Web/Mod/WsDeflate.cp | проверен | 80 / 28 / 63 | 4 | 122s |  |
| Web/ModActive/Chain.cp | заблокирован | procedure 'Chain_Init' expects 1 argument(s), got 2 |  |  |  |
| Web/ModActive/Client.cp | проверен | 114 / 31 / 133 | 9 | 153s |  |
| Web/ModActive/Elm.cp | проверен | 87 / 36 / 372 | 26 | 157s |  |
| Web/ModActive/Form.cp | заблокирован | procedure 'State_Str' expects 3 argument(s), got 2 |  |  |  |
| Web/ModActive/H2.cp | заблокирован | procedure 'Session_Feed' expects 2 argument(s), got 7 |  |  |  |
| Web/ModActive/H2Client.cp | заблокирован | procedure 'Conn_Decode' expects 4 argument(s), got 5 |  |  |  |
| Web/ModActive/H3.cp | заблокирован | procedure 'Session_Begin' expects 6 argument(s), got 1 |  |  |  |
| Web/ModActive/H3Transport.cp | проверен | 235 / 66 / 188 | 27 | 153s |  |
| Web/ModActive/Qpack.cp | проверен | 193 / 54 / 528 | 10 | 170s |  |
| Web/ModActive/Quic.cp | заблокирован | procedure 'Endpoint_Add' expects 2 argument(s), got 3 |  |  |  |
| Web/ModActive/QuicCrypto.cp | заблокирован | процедура импорта `CryptoCiphers.NewCipher` отброшена в заглушке (тип параметра) |  |  |  |
| Web/ModActive/QuicServer.cp | проверен | 35 / 5 / 3 | 7 | 7s |  |
| Web/ModActive/QuicWire.cp | проверен | 102 / 54 / 9 | 4 | 37s |  |
| Web/ModActive/Reload.cp | проверен | 14 / 0 / 9 | 3 | 87s |  |
| Web/ModActive/Reply.cp | проверен | 211 / 44 / 431 | 35 | 153s |  |
| Web/ModActive/Server.cp | заблокирован | procedure 'Server_Handle' has no return value and cannot be used in an expression |  |  |  |
| Web/ModActive/Sse.cp | проверен | 80 / 22 / 131 | 1 | 162s |  |
| Web/ModActive/Static.cp | проверен | 70 / 9 / 9 | 3 | 31s |  |
| Web/ModActive/Tls.cp | проверен | 25 / 9 / 40 | 8 | 154s |  |
| Web/ModActive/Transport.cp | проверен | 126 / 33 / 28 | 3 | 87s |  |
| Web/ModActive/TransportH2.cp | проверен | 61 / 13 / 8 | 33 | 110s |  |
| Web/ModActive/Upload.cp | проверен | 12 / 7 / 3 | 3 | 1s |  |
| Web/ModActive/WsActor.cp | проверен | 110 / 37 / 35 | 0 | 81s |  |
| Web/ModActive/WsClient.cp | заблокирован | procedure 'Conn_Close' expects 2 argument(s), got 1 |  |  |  |
| Web/ModActive/WsServer.cp | проверен | 232 / 28 / 79 | 3 | 144s |  |
| Web_dev/Mod/Bench.cp | проверен | 2 / 3 / 1 | 3 | 1s |  |
| Web_dev/Mod/BenchChain.cp | проверен | 0 / 1 / 0 | 2 | 0s |  |
| Web_dev/Mod/Chain.cp | проверен | 28 / 10 / 425 | 28 | 159s |  |
| Web_dev/Mod/Client.cp | проверен | 10 / 4 / 96 | 3 | 153s |  |
| Web_dev/Mod/Compress.cp | проверен | 44 / 11 / 181 | 17 | 153s |  |
| Web_dev/Mod/CompressServe.cp | проверен | 57 / 3 / 30 | 4 | 111s |  |
| Web_dev/Mod/Deflate.cp | проверен | 271 / 18 / 115 | 9 | 153s |  |
| Web_dev/Mod/DeflateData.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/Early.cp | проверен | 10 / 5 / 13 | 6 | 119s |  |
| Web_dev/Mod/Elm.cp | проверен | 88 / 7 / 6 | 52 | 107s |  |
| Web_dev/Mod/Form.cp | проверен | 94 / 5 / 50 | 15 | 88s |  |
| Web_dev/Mod/H2.cp | проверен | 33 / 17 / 16 | 26 | 156s |  |
| Web_dev/Mod/H2Cli.cp | проверен | 44 / 11 / 144 | 5 | 154s |  |
| Web_dev/Mod/H2Client.cp | проверен | 81 / 16 / 271 | 14 | 154s |  |
| Web_dev/Mod/H2Compress.cp | проверен | 26 / 8 / 72 | 2 | 154s |  |
| Web_dev/Mod/H2Serve.cp | проверен | 15 / 14 / 2 | 8 | 2s |  |
| Web_dev/Mod/H2Tail.cp | проверен | 67 / 21 / 101 | 56 | 156s |  |
| Web_dev/Mod/H2Tls.cp | проверен | 31 / 9 / 183 | 5 | 153s |  |
| Web_dev/Mod/H2Up.cp | проверен | 66 / 34 / 29 | 31 | 156s |  |
| Web_dev/Mod/H3.cp | проверен | 42 / 13 / 129 | 25 | 153s |  |
| Web_dev/Mod/H3Serve.cp | проверен | 59 / 15 / 153 | 1 | 160s |  |
| Web_dev/Mod/H3Transport.cp | проверен | 77 / 34 / 144 | 40 | 153s |  |
| Web_dev/Mod/Hpack.cp | проверен | 72 / 0 / 8 | 10 | 102s |  |
| Web_dev/Mod/Http.cp | проверен | 40 / 4 / 44 | 14 | 156s |  |
| Web_dev/Mod/Json.cp | проверен | 162 / 47 / 63 | 2 | 98s |  |
| Web_dev/Mod/JsonPkg.cp | заблокирован | integer literal '9223372036854775807' is too large |  |  |  |
| Web_dev/Mod/Multipart.cp | проверен | 63 / 18 / 37 | 17 | 157s |  |
| Web_dev/Mod/Qpack.cp | проверен | 170 / 4 / 90 | 1 | 171s |  |
| Web_dev/Mod/Quic.cp | проверен | 65 / 36 / 167 | 57 | 153s |  |
| Web_dev/Mod/QuicCrypto.cp | проверен | 156 / 10 / 11 | 6 | 115s |  |
| Web_dev/Mod/QuicData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/QuicServer.cp | проверен | 34 / 7 / 123 | 7 | 169s |  |
| Web_dev/Mod/QuicWire.cp | проверен | 5 / 2 / 10 | 1 | 4s |  |
| Web_dev/Mod/Reload.cp | проверен | 15 / 4 / 28 | 36 | 155s |  |
| Web_dev/Mod/ReloadApp.cp | проверен | 8 / 3 / 2 | 0 | 3s |  |
| Web_dev/Mod/ReloadAppB.cp | проверен | 8 / 3 / 2 | 0 | 2s |  |
| Web_dev/Mod/ReloadBox.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadChain.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Web_dev/Mod/ReloadHalf.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Web_dev/Mod/ReloadMulti.cp | проверен | 14 / 2 / 0 | 0 | 3s |  |
| Web_dev/Mod/ReloadMultiB.cp | проверен | 14 / 2 / 0 | 0 | 4s |  |
| Web_dev/Mod/ReloadNoClose.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Web_dev/Mod/ReloadRb.cp | проверен | 7 / 3 / 1 | 0 | 2s |  |
| Web_dev/Mod/ReloadRbB.cp | проверен | 7 / 3 / 1 | 0 | 3s |  |
| Web_dev/Mod/ReloadSrc.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadWsl.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Web_dev/Mod/Reply.cp | проверен | 43 / 6 / 29 | 9 | 154s |  |
| Web_dev/Mod/Server.cp | проверен | 44 / 20 / 41 | 32 | 157s |  |
| Web_dev/Mod/Sse.cp | проверен | 17 / 8 / 18 | 7 | 156s |  |
| Web_dev/Mod/Transport.cp | проверен | 44 / 0 / 16 | 2 | 68s |  |
| Web_dev/Mod/TransportH2.cp | проверен | 24 / 14 / 24 | 44 | 163s |  |
| Web_dev/Mod/Upload.cp | проверен | 34 / 23 / 142 | 23 | 154s |  |
| Web_dev/Mod/Ws.cp | проверен | 14 / 0 / 4 | 0 | 2s |  |
| Web_dev/Mod/WsActor.cp | проверен | 116 / 8 / 17 | 24 | 162s |  |
| Web_dev/Mod/WsClient.cp | проверен | 24 / 5 / 148 | 4 | 153s |  |
| Web_dev/Mod/WsDeflate.cp | проверен | 95 / 12 / 258 | 33 | 153s |  |
| Web_dev/Mod/WsDeflateCli.cp | проверен | 2 / 0 / 39 | 2 | 63s |  |
| Web_dev/Mod/WsEcho.cp | проверен | 0 / 4 / 0 | 3 | 2s |  |
| Web_dev/Mod/WsServer.cp | проверен | 12 / 14 / 47 | 13 | 157s |  |
| Web_dev/Mod/WsTls.cp | проверен | 25 / 8 / 150 | 4 | 154s |  |
| Web_dev/Mod/WtServe.cp | проверен | 85 / 23 / 151 | 0 | 142s |  |
| Web_dev/Mod64/Scale.cp | проверен | 32 / 5 / 23 | 4 | 155s |  |
| Win/Mod/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Backends.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod/Bitmaps.cp | заблокирован | тип импорта `WinApi.HBITMAP` не выражен в заглушке |  |  | GUI |
| Win/Mod/CFrames.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  | GUI |
| Win/Mod/Clipboard.cp | заблокирован | тип импорта `WinOle.IDataObject` не выражен в заглушке |  |  | GUI |
| Win/Mod/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 0s | GUI |
| Win/Mod/Config.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Win/Mod/Console.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Win/Mod/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Dates.cp | заблокирован | тип импорта `WinApi.SYSTEMTIME` не выражен в заглушке |  |  |  |
| Win/Mod/Dialog.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Env.cp | заблокирован | тип импорта `WinApi.RetCommandLineToArgvW` не выражен в заглушке |  |  |  |
| Win/Mod/Files.cp | заблокирован | unknown constant 'WinApi.INVALID_HANDLE_VALUE' |  |  |  |
| Win/Mod/Files64.cp | заблокирован | unknown constant 'HostFiles.pathLen' |  |  |  |
| Win/Mod/Fonts.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gui.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  |  |
| Win/Mod/Init.cp | заблокирован | тип импорта `WinApi.MSG` не выражен в заглушке |  |  | GUI |
| Win/Mod/IntDialog.cp | заблокирован | тип импорта `WinApi.HMODULE` не выражен в заглушке |  |  |  |
| Win/Mod/IntInit.cp | проверен | 0 / 0 / 0 | 2 | 0s | GUI |
| Win/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/Kernel.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  |  |
| Win/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Mechanisms.cp | заблокирован | тип импорта `WinOle.IDropSource` не выражен в заглушке |  |  | GUI |
| Win/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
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
| Win/Mod/SqlOdbc.cp | заблокирован | процедура импорта `WinApi.MessageBoxW` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod/SqlOdbc3.cp | заблокирован | процедура импорта `WinApi.MessageBoxW` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod/TabFrames.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod/TextConv.cp | заблокирован | тип импорта `WinApi.HGLOBAL` не выражен в заглушке |  |  | GUI |
| Win/Mod/Windows.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod64/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Backends.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod64/Bitmaps.cp | заблокирован | тип импорта `WinApi.HBITMAP` не выражен в заглушке |  |  | GUI |
| Win/Mod64/CFrames.cp | заблокирован | разбор: expected identifier, found 'TRUE' ('TRUE') |  |  | GUI |
| Win/Mod64/Clipboard.cp | заблокирован | тип импорта `O.STGMEDIUM` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Cmds.cp | проверен | 0 / 0 / 0 | 4 | 1s | GUI |
| Win/Mod64/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Win/Mod64/Console.cp | заблокирован | процедура импорта `A.WideCharToMultiByte` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Dates.cp | заблокирован | тип импорта `WinApi.SYSTEMTIME` не выражен в заглушке |  |  |  |
| Win/Mod64/Dialog.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod64/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Env.cp | заблокирован | тип импорта `WinApi.RetCommandLineToArgvW` не выражен в заглушке |  |  |  |
| Win/Mod64/Files.cp | заблокирован | тип импорта `A.WIN32_FIND_DATAW` не выражен в заглушке |  |  |  |
| Win/Mod64/Files64.cp | заблокирован | тип импорта `A.WIN32_FIND_DATAW` не выражен в заглушке |  |  |  |
| Win/Mod64/Fonts.cp | заблокирован | тип импорта `WinApi.HANDLE` не выражен в заглушке |  |  | GUI |
| Win/Mod64/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gui.cp | заблокирован | тип импорта `A.MSG` не выражен в заглушке |  |  |  |
| Win/Mod64/Init.cp | заблокирован | тип импорта `WinApi.MSG` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Kernel.cp | заблокирован | процедура импорта `A.VirtualQuery` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Win/Mod64/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Mechanisms.cp | заблокирован | тип импорта `O.STGMEDIUM` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ntdll.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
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
| Win/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 1s | GUI |
| Win/Mod64/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/SqlOdbc.cp | заблокирован | процедура импорта `WinApi.MessageBoxW` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64/SqlOdbc3.cp | заблокирован | процедура импорта `WinApi.MessageBoxW` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64/TabFrames.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod64/TextConv.cp | заблокирован | тип импорта `WinApi.HGLOBAL` не выражен в заглушке |  |  | GUI |
| Win/Mod64/Trace.cp | заблокирован | процедура импорта `A.GetLastError` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64/Windows.cp | заблокирован | разбор: expected identifier, found 'FALSE' ('FALSE') |  |  | GUI |
| Win/Mod64Active/AsyncWork.cp | заблокирован | тип импорта `A.RTL_CRITICAL_SECTION` не выражен в заглушке |  |  |  |
| Win/Mod64Active/BCrypt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Console.cp | заблокирован | процедура импорта `A.WideCharToMultiByte` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64Active/Kernel.cp | заблокирован | процедура импорта `A.VirtualQuery` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64Active/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Os.cp | заблокирован | процедура импорта `A.MultiByteToWideChar` отброшена в заглушке (тип параметра) |  |  |  |
| Win/Mod64Active/Sock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Xhtml/Mod/EntitySets.cp | проверен | 1 / 6 / 0 | 0 | 0s |  |
| Xhtml/Mod/Exporter.cp | проверен | 43 / 31 / 10 | 13 | 52s | GUI |
| Xhtml/Mod/StdFileWriters.cp | проверен | 58 / 14 / 72 | 7 | 150s |  |
| Xhtml/Mod/TextTableMarkers.cp | проверен | 58 / 1 / 11 | 0 | 4s | GUI |
| Xhtml/Mod/Writers.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
