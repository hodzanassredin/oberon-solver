# Покрытие active_bb модулями (диалект CP)

Сгенерировано `scripts/sweep/sweep.sh` (прогон от 2026-12-26); см. `active_bb.md`. Числа: proved / failed / unknown режима безопасности; SKIPPED — число пропущенных процедур.

| модуль | статус | безопасность: proved / failed / unknown или причина | SKIPPED | время | GUI |
|---|---|---|---|---|---|
| Actor/ModActive/Dense.cp | проверен | 126 / 35 / 34 | 16 | 59s |  |
| Actor/ModActive/FileJournal.cp | проверен | 98 / 39 / 21 | 8 | 239s |  |
| Actor/ModActive/Flow.cp | проверен | 164 / 38 / 56 | 0 | 55s |  |
| Actor/ModActive/Journal.cp | проверен | 146 / 16 / 90 | 0 | 134s |  |
| Actor/ModActive/KvJournal.cp | проверен | 158 / 21 / 192 | 6 | 242s |  |
| Actor/ModActive/Rx.cp | проверен | 1074 / 15 / 2324 | 12 | 675s |  |
| Actor/ModActive/Seq.cp | проверен | 171 / 14 / 44 | 9 | 127s |  |
| Actor/ModActive/V.cp | проверен | 52 / 34 / 26 | 294 | 259s |  |
| Actor/ModActive/VDebug.cp | проверен | 70 / 18 / 92 | 12 | 925s |  |
| Actor/ModActive/VDebugView.cp | проверен | 6 / 8 / 4 | 24 | 56s | GUI |
| Actor/ModActive/VGrain.cp | проверен | 54 / 23 / 220 | 172 | 221s |  |
| Actor/ModActive/VHash.cp | проверен | 16 / 6 / 10 | 0 | 5s |  |
| Actor/ModActive/VJournal.cp | проверен | 87 / 25 / 24 | 19 | 65s |  |
| Actor/ModActive/VNet.cp | проверен | 122 / 27 / 23 | 48 | 269s |  |
| Actor/ModActive/VNetTcp.cp | проверен | 106 / 20 / 15 | 9 | 241s |  |
| Actor/ModActive/VOs.cp | проверен | 1 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VOs__Lin.cp | проверен | 4 / 4 / 2 | 1 | 0s |  |
| Actor/ModActive/VOs__Win.cp | проверен | 13 / 3 / 3 | 4 | 1s |  |
| Actor/ModActive/VPersist.cp | проверен | 119 / 23 / 46 | 23 | 67s |  |
| Actor/ModActive/VRemind.cp | проверен | 25 / 31 / 21 | 43 | 46s |  |
| Actor/ModActive/VSec.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor/ModActive/VSim.cp | проверен | 130 / 35 / 15 | 18 | 175s |  |
| Actor/ModActive/VSimNet.cp | проверен | 18 / 5 / 11 | 3 | 2s |  |
| Actor/ModActive/VStream.cp | проверен | 79 / 23 / 121 | 8 | 219s |  |
| Actor/ModActive/VTask.cp | проверен | 125 / 32 / 6 | 8 | 166s |  |
| Actor/ModActive/VTls.cp | проверен | 35 / 7 / 7 | 75 | 60s |  |
| Actor/ModActive/VWindow.cp | проверен | 41 / 32 / 24 | 1 | 169s |  |
| Actor_dev/Mod/Atomic.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/Dense.cp | проверен | 335 / 112 / 168 | 0 | 404s |  |
| Actor_dev/Mod/DenseStress.cp | проверен | 46 / 13 / 57 | 3 | 369s |  |
| Actor_dev/Mod/DenseUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/DenseUnloadCode.cp | проверен | 0 / 2 / 3 | 0 | 0s |  |
| Actor_dev/Mod/Flow.cp | проверен | 1027 / 330 / 104 | 0 | 110s |  |
| Actor_dev/Mod/GdbProbe.cp | проверен | 29 / 11 / 35 | 0 | 10s |  |
| Actor_dev/Mod/GrainUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Actor_dev/Mod/GrainUnloadCode.cp | проверен | 0 / 14 / 1 | 0 | 1s |  |
| Actor_dev/Mod/LayoutProbe.cp | проверен | 18 / 7 / 93 | 11 | 619s |  |
| Actor_dev/Mod/Rx.cp | проверен | 1682 / 664 / 77 | 0 | 2390s |  |
| Actor_dev/Mod/Seq.cp | проверен | 354 / 110 / 66 | 0 | 218s |  |
| Actor_dev/Mod/Swap.cp | проверен | 185 / 0 / 181 | 1 | 518s |  |
| Actor_dev/Mod/SwapArr1.cp | проверен | 280 / 3 / 1 | 0 | 7s |  |
| Actor_dev/Mod/SwapArr2.cp | проверен | 269 / 13 / 1 | 0 | 6s |  |
| Actor_dev/Mod/SwapArr3.cp | проверен | 62 / 3 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapGrid1.cp | проверен | 0 / 0 / 0 | 1 | 6s |  |
| Actor_dev/Mod/SwapGrid2.cp | проверен | 0 / 0 / 0 | 1 | 4s |  |
| Actor_dev/Mod/SwapGrid3.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapGrid4.cp | проверен | 155 / 0 / 0 | 0 | 91s |  |
| Actor_dev/Mod/SwapGrid5.cp | проверен | 103 / 1 / 0 | 0 | 11s |  |
| Actor_dev/Mod/SwapHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK1.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapK2.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapMsg.cp | проверен | 0 / 2 / 2 | 0 | 0s |  |
| Actor_dev/Mod/SwapRx1.cp | проверен | 576 / 323 / 0 | 0 | 13s |  |
| Actor_dev/Mod/SwapRx2.cp | проверен | 576 / 323 / 0 | 0 | 14s |  |
| Actor_dev/Mod/SwapRx3.cp | проверен | 576 / 323 / 0 | 0 | 12s |  |
| Actor_dev/Mod/SwapSame.cp | проверен | 24 / 1 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSameB.cp | проверен | 36 / 2 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSameUse.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/SwapSeq1.cp | проверен | 123 / 24 / 0 | 0 | 13s |  |
| Actor_dev/Mod/SwapSeq2.cp | проверен | 123 / 24 / 0 | 0 | 14s |  |
| Actor_dev/Mod/SwapV1.cp | проверен | 72 / 4 / 13 | 0 | 0s |  |
| Actor_dev/Mod/SwapV2.cp | проверен | 60 / 5 / 13 | 0 | 1s |  |
| Actor_dev/Mod/ThreadsLibc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Actor_dev/Mod/ThreadsProbe.cp | проверен | 90 / 39 / 19 | 8 | 73s |  |
| Actor_dev/Mod/V.cp | проверен | 200 / 12 / 95 | 2 | 581s |  |
| Actor_dev/Mod/VAnts.cp | проверен | 965 / 47 / 216 | 0 | 343s |  |
| Actor_dev/Mod/VAntsNet.cp | проверен | 50 / 48 / 52 | 38 | 252s |  |
| Actor_dev/Mod/VAntsStress.cp | проверен | 5 / 9 / 43 | 4 | 151s |  |
| Actor_dev/Mod/VAntsTest.cp | проверен | 18 / 7 / 35 | 1 | 19s |  |
| Actor_dev/Mod/VDebug.cp | проверен | 91 / 14 / 99 | 12 | 166s | GUI |
| Actor_dev/Mod/VDebugGui.cp | проверен | 15 / 5 / 3 | 1 | 3s | GUI |
| Actor_dev/Mod/VGrain.cp | проверен | 1384 / 78 / 88 | 5 | 1377s |  |
| Actor_dev/Mod/VGrainLog.cp | проверен | 94 / 17 / 15 | 8 | 426s |  |
| Actor_dev/Mod/VGrainPar.cp | проверен | 2400 / 159 / 11 | 18 | 317s |  |
| Actor_dev/Mod/VGrainStress.cp | проверен | 207 / 17 / 72 | 4 | 370s |  |
| Actor_dev/Mod/VJournal.cp | проверен | 499 / 56 / 44 | 10 | 231s |  |
| Actor_dev/Mod/VNet.cp | проверен | 530 / 97 / 905 | 9 | 610s |  |
| Actor_dev/Mod/VNetTcp.cp | проверен | 91 / 6 / 12 | 0 | 63s |  |
| Actor_dev/Mod/VNode.cp | проверен | 110 / 14 / 1 | 9 | 48s |  |
| Actor_dev/Mod/VOs.cp | проверен | 55 / 10 / 4 | 0 | 3s |  |
| Actor_dev/Mod/VPar.cp | проверен | 433 / 9 / 3 | 59 | 215s |  |
| Actor_dev/Mod/VPersist.cp | проверен | 864 / 109 / 2044 | 42 | 1472s |  |
| Actor_dev/Mod/VProf.cp | проверен | 206 / 5 / 192 | 3 | 267s |  |
| Actor_dev/Mod/VProfBench.cp | проверен | 52 / 2 / 19 | 1 | 69s |  |
| Actor_dev/Mod/VProfBenchOn.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Actor_dev/Mod/VProfBenchSamp.cp | проверен | 0 / 0 / 2 | 0 | 1s |  |
| Actor_dev/Mod/VRemind.cp | проверен | 321 / 69 / 97 | 3 | 1186s |  |
| Actor_dev/Mod/VRemindStress.cp | проверен | 6 / 2 / 3 | 5 | 14s |  |
| Actor_dev/Mod/VSim.cp | проверен | 762 / 20 / 104 | 1 | 255s |  |
| Actor_dev/Mod/VSimNet.cp | проверен | 107 / 18 / 34 | 7 | 466s |  |
| Actor_dev/Mod/VStream.cp | проверен | 185 / 19 / 58 | 13 | 172s |  |
| Actor_dev/Mod/VStress.cp | проверен | 483 / 39 / 60 | 9 | 385s |  |
| Actor_dev/Mod/VStressUtil.cp | проверен | 17 / 3 / 5 | 0 | 3s |  |
| Actor_dev/Mod/VSup.cp | проверен | 324 / 24 / 95 | 1 | 92s |  |
| Actor_dev/Mod/VTask.cp | проверен | 135 / 9 / 70 | 0 | 68s |  |
| Actor_dev/Mod/VTls.cp | проверен | 56 / 5 / 14 | 85 | 126s |  |
| Actor_dev/Mod/VTlsData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Actor_dev/Mod/VWindow.cp | проверен | 464 / 38 / 47 | 7 | 403s |  |
| Actor_dev/Mod/VWorkers.cp | проверен | 7 / 5 / 10 | 8 | 38s |  |
| Actor_dev/Mod/ZeroProbe.cp | проверен | 106 / 5 / 16 | 4 | 282s |  |
| Actor_dev/Mod64/VGui.cp | проверен | 36 / 1 / 10 | 2 | 3s |  |
| Aitools/Mod/ExportBlackBox.cp | проверен | 15 / 6 / 0 | 5 | 10s | GUI |
| Aitools/Mod/ImportCp.cp | проверен | 11 / 2 / 25 | 1 | 15s | GUI |
| Async/Mod64/WinSock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Async/Mod64Active/Computon.cp | проверен | 76 / 22 / 9 | 28 | 89s |  |
| Async/Mod64Active/Mpi.cp | проверен | 16 / 9 / 1 | 10 | 39s |  |
| Async/Mod64Active/Work.cp | проверен | 10 / 4 / 3 | 0 | 3s |  |
| Async/Mod64Active/WorkLin.cp | проверен | 37 / 1 / 6 | 8 | 7s |  |
| Async/ModActive/Chan.cp | проверен | 14 / 2 / 0 | 0 | 1s |  |
| Async/ModActive/Event.cp | проверен | 179 / 159 / 16 | 4 | 159s |  |
| Async/ModActive/IO.cp | проверен | 13 / 2 / 10 | 0 | 18s |  |
| Async/ModActive/Once.cp | проверен | 102 / 3 / 0 | 0 | 2s |  |
| Async/ModActive/Proto.cp | проверен | 136 / 34 / 30 | 4 | 100s |  |
| Async/ModActive/Select.cp | проверен | 159 / 31 / 19 | 12 | 66s |  |
| Async/ModActive/Stm.cp | проверен | 180 / 197 / 78 | 5 | 321s |  |
| Async_dev/Mod/Channels.cp | проверен | 222 / 31 / 91 | 0 | 120s |  |
| Async_dev/Mod/CtxChan.cp | проверен | 398 / 12 / 83 | 0 | 61s |  |
| Async_dev/Mod/CtxSleep.cp | проверен | 89 / 6 / 19 | 0 | 9s |  |
| Async_dev/Mod/Events.cp | проверен | 334 / 8 / 942 | 3 | 2170s |  |
| Async_dev/Mod/IO.cp | проверен | 178 / 3 / 75 | 0 | 2224s |  |
| Async_dev/Mod/Poller.cp | тайм-аут | — |  | > 3600 s |  |
| Async_dev/Mod/Protocol.cp | проверен | 83 / 11 / 48 | 0 | 123s |  |
| Async_dev/Mod/Stm.cp | проверен | 200 / 35 / 106 | 10 | 108s |  |
| Async_dev/Mod64/Bench.cp | проверен | 230 / 20 / 127 | 5 | 110s |  |
| Async_dev/Mod64/Computons.cp | проверен | 120 / 12 / 90 | 2 | 93s |  |
| Async_dev/Mod64/Mpi.cp | проверен | 29 / 1 / 13 | 0 | 41s |  |
| Async_dev/Mod64/Stacks.cp | проверен | 127 / 8 / 58 | 1 | 48s |  |
| Async_dev/Mod64/Workers.cp | проверен | 7 / 0 / 17 | 3 | 37s |  |
| Async_dev/Mod64Active/WinWorkers.cp | проверен | 7 / 0 / 17 | 3 | 60s |  |
| Cas/Mod/Change.cp | проверен | 105 / 24 / 26 | 7 | 208s |  |
| Cas/Mod/Chunk.cp | проверен | 34 / 2 / 0 | 0 | 11s |  |
| Cas/Mod/Files.cp | проверен | 44 / 22 / 0 | 3 | 5s |  |
| Cas/Mod/Hash.cp | проверен | 93 / 7 / 67 | 1 | 95s |  |
| Cas/Mod/Store.cp | проверен | 84 / 3 / 7 | 0 | 12s |  |
| Cas/Mod/Tree.cp | проверен | 64 / 17 / 11 | 1 | 69s |  |
| Cas_dev/Mod/Bench.cp | проверен | 52 / 0 / 26 | 0 | 114s |  |
| Cas_dev/Mod/Change.cp | проверен | 54 / 8 / 61 | 0 | 5s |  |
| Cas_dev/Mod/Chunk.cp | проверен | 152 / 7 / 36 | 0 | 145s |  |
| Cas_dev/Mod/Hash.cp | проверен | 69 / 7 / 20 | 0 | 15s |  |
| Cas_dev/Mod/Store.cp | проверен | 143 / 16 / 58 | 1 | 82s |  |
| Cas_dev/Mod/Tree.cp | проверен | 196 / 22 / 132 | 1 | 170s |  |
| Check/Mod/CCallAlias.cp | проверен | 2 / 0 / 22 | 0 | 1s |  |
| Check/Mod/Callback64.cp | проверен | 0 / 2 / 1 | 2 | 0s |  |
| Check/Mod/Callback64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Callback64Native.cp | проверен | 0 / 2 / 0 | 1 | 0s |  |
| Check/Mod/Callback64Probe.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Charts.cp | проверен | 1484 / 30 / 846 | 0 | 380s | GUI |
| Check/Mod/Cmds.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Check/Mod/CodeDataGap.cp | проверен | 12 / 0 / 4 | 0 | 1s |  |
| Check/Mod/Combo.cp | проверен | 14 / 0 / 0 | 0 | 5s |  |
| Check/Mod/Compiler64.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Check/Mod/DialogGet.cp | проверен | 0 / 2 / 0 | 2 | 1s |  |
| Check/Mod/Elf64.cp | проверен | 15 / 3 / 12 | 0 | 3s |  |
| Check/Mod/Elf64State.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Files64.cp | проверен | 7 / 3 / 0 | 0 | 1s |  |
| Check/Mod/HeapSpy.cp | проверен | 16 / 0 / 0 | 1 | 29s | GUI |
| Check/Mod/HeapSpyAuto.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Check/Mod/HrKernel32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/HrTest.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/HrUser32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/InsistentActions.cp | проверен | 4 / 0 / 2 | 0 | 0s |  |
| Check/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Kernel2.cp | проверен | 30 / 1 / 0 | 3 | 56s |  |
| Check/Mod/Librarian.cp | проверен | 4 / 1 / 4 | 0 | 2s | GUI |
| Check/Mod/LinDrag64.cp | проверен | 9 / 5 / 10 | 2 | 98s | GUI |
| Check/Mod/LinDragAuto64.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk3.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LinGtk3Auto.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4.cp | проверен | 31 / 11 / 11 | 5 | 263s | GUI |
| Check/Mod/LinGtk4Auto.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinGtk4Manual.cp | проверен | 2 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinGui64.cp | проверен | 2 / 6 / 1 | 1 | 10s | GUI |
| Check/Mod/LinGuiAuto64.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Check/Mod/LinHeap64.cp | проверен | 5 / 4 / 0 | 5 | 1s |  |
| Check/Mod/LinMath64.cp | проверен | 6 / 0 / 1 | 0 | 1s |  |
| Check/Mod/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinPrinting.cp | проверен | 16 / 13 / 3 | 2 | 144s | GUI |
| Check/Mod/LinPrintingAuto.cp | проверен | 1 / 0 / 2 | 0 | 1s |  |
| Check/Mod/LinScroll.cp | проверен | 10 / 0 / 6 | 0 | 5s | GUI |
| Check/Mod/LinScrollAuto.cp | проверен | 2 / 0 / 1 | 0 | 0s |  |
| Check/Mod/LinSignalApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/LinSignals.cp | проверен | 10 / 4 / 8 | 1 | 3s |  |
| Check/Mod/LinTextDrag.cp | проверен | 3 / 6 / 10 | 0 | 10s | GUI |
| Check/Mod/LinTextDragAuto.cp | проверен | 2 / 0 / 1 | 0 | 1s |  |
| Check/Mod/LoaderBroken.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Check/Mod/LoaderDep.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Check/Mod/LoaderLegacy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/LoaderPlugin.cp | проверен | 4 / 4 / 1 | 1 | 12s |  |
| Check/Mod/LoaderState.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/Log.cp | проверен | 56 / 11 / 112 | 0 | 205s |  |
| Check/Mod/Loop.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| Check/Mod/Math64.cp | проверен | 0 / 2 / 0 | 19 | 0s |  |
| Check/Mod/MaxMemory.cp | проверен | 13 / 0 / 1 | 0 | 1s |  |
| Check/Mod/MdiAuto64.cp | проверен | 1 / 0 / 2 | 0 | 1s |  |
| Check/Mod/MdiColorAuto32.cp | проверен | 1 / 0 / 2 | 0 | 1s |  |
| Check/Mod/MdiFramework64.cp | проверен | 1 / 0 / 0 | 1 | 68s | GUI |
| Check/Mod/Multiline.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/Pe64Dep.cp | проверен | 0 / 2 / 0 | 0 | 5s |  |
| Check/Mod/Pe64Main.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64MainGui.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Check/Mod/Pe64User32.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResourceApi64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/PeResources32.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/PeResources64.cp | проверен | 1 / 0 / 5 | 0 | 1s |  |
| Check/Mod/Position.cp | проверен | 5 / 1 / 3 | 0 | 2s | GUI |
| Check/Mod/RastersPng.cp | проверен | 7 / 9 / 26 | 0 | 43s | GUI |
| Check/Mod/RealFormat64.cp | проверен | 0 / 1 / 37 | 0 | 0s |  |
| Check/Mod/SandBox.cp | проверен | 3 / 3 / 0 | 2 | 1s |  |
| Check/Mod/Selectors.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/SymLinks.cp | проверен | 12 / 6 / 0 | 0 | 2s |  |
| Check/Mod/TestHr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/TimedExecute.cp | проверен | 0 / 0 / 3 | 0 | 1s |  |
| Check/Mod/Wheeler.cp | проверен | 375 / 4 / 2 | 0 | 16s | GUI |
| Check/Mod/WinApi64.cp | проверен | 0 / 1 / 0 | 3 | 9s |  |
| Check/Mod/WinBitmapLayout64.cp | проверен | 0 / 0 / 0 | 0 | 8s |  |
| Check/Mod/WinCFrames64.cp | проверен | 4 / 2 / 0 | 1 | 14s | GUI |
| Check/Mod/WinCFramesLayout64.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Check/Mod/WinClipboard64.cp | проверен | 4 / 10 / 29 | 1 | 162s | GUI |
| Check/Mod/WinClipboardConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinColor32.cp | проверен | 0 / 2 / 3 | 3 | 23s | GUI |
| Check/Mod/WinColor64.cp | проверен | 7 / 5 / 12 | 0 | 68s | GUI |
| Check/Mod/WinCtlLayout64.cp | проверен | 0 / 0 / 0 | 0 | 3s |  |
| Check/Mod/WinDrag64.cp | проверен | 5 / 16 / 18 | 8 | 158s | GUI |
| Check/Mod/WinDragConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinDragProbe64.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check/Mod/WinExternal64.cp | проверен | 1 / 0 / 1 | 3 | 12s | GUI |
| Check/Mod/WinExternalConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinFiles64.cp | проверен | 54 / 11 / 59 | 2 | 678s |  |
| Check/Mod/WinFilesLong64.cp | проверен | 49 / 11 / 33 | 11 | 684s |  |
| Check/Mod/WinFramework64.cp | проверен | 8 / 0 / 3 | 1 | 176s | GUI |
| Check/Mod/WinFrameworkAuto64.cp | проверен | 1 / 0 / 2 | 0 | 1s |  |
| Check/Mod/WinGui64.cp | проверен | 0 / 0 / 0 | 0 | 8s |  |
| Check/Mod/WinGuiConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinHeap64.cp | проверен | 7 / 5 / 4 | 5 | 42s | GUI |
| Check/Mod/WinHeapConfig64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinKernel64.cp | проверен | 1 / 3 / 0 | 1 | 2s |  |
| Check/Mod/WinKernel64Recovery.cp | проверен | 1 / 4 / 1 | 2 | 2s |  |
| Check/Mod/WinKernel64Recursive.cp | проверен | 1 / 2 / 0 | 0 | 1s |  |
| Check/Mod/WinLoader64.cp | проверен | 4 / 3 / 4 | 1 | 32s |  |
| Check/Mod/WinMMLayout64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinMath64.cp | проверен | 0 / 1 / 0 | 1 | 2s |  |
| Check/Mod/WinNetLayout64.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Check/Mod/WinPrinting64.cp | проверен | 0 / 1 / 1 | 1 | 20s | GUI |
| Check/Mod/WinProfiler64.cp | проверен | 8 / 9 / 9 | 0 | 121s |  |
| Check/Mod/WinProfilerAuto64.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Check/Mod/WinRealFormat64.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Check/Mod/WinStartup64.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Check/Mod/WinSubsystem64.cp | проверен | 0 / 0 / 0 | 2 | 13s |  |
| Check/Mod/WinV24Layout64.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Check/Mod/WindowsTitles.cp | проверен | 1 / 1 / 2 | 0 | 0s | GUI |
| Check/Mod64/LinPrintApi.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Check_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Com/Mod/Aggregate.cp | проверен | 9 / 0 / 7 | 3 | 10s |  |
| Com/Mod/Connect.cp | проверен | 145 / 10 / 6 | 14 | 132s |  |
| Com/Mod/Debug.cp | проверен | 37 / 1 / 24 | 6 | 311s | GUI |
| Com/Mod/Enum.cp | проверен | 109 / 10 / 12 | 4 | 74s |  |
| Com/Mod/EnumRect.cp | проверен | 33 / 1 / 2 | 0 | 18s |  |
| Com/Mod/InterfaceGen.cp | проверен | 7 / 6 / 12 | 6 | 80s | GUI |
| Com/Mod/Koala.cp | проверен | 0 / 2 / 0 | 1 | 9s |  |
| Com/Mod/KoalaDll.cp | проверен | 0 / 3 / 0 | 2 | 11s |  |
| Com/Mod/KoalaExe.cp | проверен | 0 / 3 / 0 | 4 | 12s |  |
| Com/Mod/KoalaTst.cp | проверен | 6 / 1 / 0 | 0 | 13s |  |
| Com/Mod/Object.cp | проверен | 69 / 25 / 10 | 3 | 29s |  |
| Com/Mod/PhoneBook.cp | проверен | 28 / 6 / 2 | 1 | 69s |  |
| Com/Mod/PhoneBookActiveX.cp | проверен | 31 / 7 / 14 | 3 | 89s |  |
| Com/Mod/PhoneBookClient.cp | проверен | 11 / 0 / 4 | 0 | 34s |  |
| Com/Mod/Tools.cp | проверен | 7 / 4 / 7 | 16 | 14s |  |
| Com/Mod/TypeLibs.cp | проверен | 40 / 29 / 33 | 26 | 176s | GUI |
| Comm/Mod/ObxStreamsClient.cp | проверен | 53 / 7 / 9 | 0 | 14s | GUI |
| Comm/Mod/ObxStreamsServer.cp | проверен | 31 / 10 / 5 | 0 | 10s | GUI |
| Comm/Mod/Streams.cp | проверен | 0 / 4 / 2 | 0 | 7s |  |
| Comm/Mod/TCP.cp | проверен | 0 / 2 / 0 | 0 | 0s |  |
| Comm/Mod/TCP__Fbsd.cp | проверен | 99 / 13 / 22 | 7 | 25s |  |
| Comm/Mod/TCP__Lin.cp | проверен | 84 / 13 / 17 | 8 | 24s |  |
| Comm/Mod/TCP__Nbsd.cp | проверен | 99 / 13 / 22 | 7 | 23s |  |
| Comm/Mod/TCP__Obsd.cp | проверен | 99 / 13 / 22 | 7 | 24s |  |
| Comm/Mod/TCP__Win.cp | проверен | 82 / 14 / 25 | 7 | 208s |  |
| Comm/Mod/V24.cp | проверен | 0 / 15 / 0 | 0 | 1s |  |
| Comm/Mod/V24__Fbsd.cp | проверен | 58 / 17 / 17 | 1 | 27s |  |
| Comm/Mod/V24__Lin.cp | проверен | 58 / 17 / 17 | 1 | 20s |  |
| Comm/Mod/V24__Nbsd.cp | проверен | 58 / 17 / 17 | 1 | 17s |  |
| Comm/Mod/V24__Obsd.cp | проверен | 58 / 17 / 17 | 1 | 17s |  |
| Comm/Mod/V24__Win.cp | проверен | 88 / 32 / 18 | 1 | 47s |  |
| Comm_dev/Mod/Fixes.cp | проверен | 21 / 1 / 12 | 0 | 59s |  |
| Comm_dev/Mod/FixesLin.cp | проверен | 13 / 0 / 0 | 0 | 0s |  |
| Comm_dev/Mod64/Resolver.cp | проверен | 3 / 0 / 9 | 1 | 7s |  |
| Cons/Mod/Compiler.cp | проверен | 28 / 12 / 57 | 0 | 49s | GUI |
| Cons/Mod/Fonts.cp | проверен | 10 / 5 / 1 | 0 | 6s | GUI |
| Cons/Mod/Interp.cp | проверен | 54 / 19 / 104 | 1 | 155s | GUI |
| Cons/Mod/Log.cp | проверен | 19 / 7 / 9 | 2 | 200s |  |
| Cons/Mod/Windows.cp | проверен | 20 / 36 / 2 | 0 | 12s | GUI |
| Crypto/Mod/AES.cp | проверен | 346 / 2 / 486 | 2 | 365s |  |
| Crypto/Mod/ARC4.cp | проверен | 91 / 19 / 5 | 0 | 24s |  |
| Crypto/Mod/ASN1.cp | проверен | 111 / 17 / 0 | 1 | 62s |  |
| Crypto/Mod/AesNi.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/AosBIT.cp | проверен | 43 / 30 / 1 | 9 | 15s |  |
| Crypto/Mod/AosBigNumbers.cp | проверен | 191 / 65 / 125 | 40 | 266s |  |
| Crypto/Mod/AosClock.cp | проверен | 28 / 3 / 12 | 0 | 2s |  |
| Crypto/Mod/AosCommStreams.cp | проверен | 19 / 6 / 9 | 4 | 3s |  |
| Crypto/Mod/AosCompat.cp | проверен | 67 / 53 / 3 | 43 | 75s |  |
| Crypto/Mod/AosDates.cp | проверен | 222 / 35 / 159 | 3 | 349s |  |
| Crypto/Mod/AosFileStreams.cp | проверен | 70 / 41 / 3 | 5 | 27s |  |
| Crypto/Mod/AosIP.cp | проверен | 92 / 0 / 25 | 3 | 124s |  |
| Crypto/Mod/AosPipes.cp | проверен | 19 / 14 / 76 | 6 | 245s |  |
| Crypto/Mod/AosRandom.cp | проверен | 188 / 15 / 2 | 4 | 144s |  |
| Crypto/Mod/AosRealConversions.cp | проверен | 0 / 7 / 0 | 7 | 0s |  |
| Crypto/Mod/AosStreams.cp | проверен | 314 / 102 / 2138 | 62 | 395s |  |
| Crypto/Mod/AosStrings.cp | проверен | 106 / 26 / 1247 | 17 | 171s |  |
| Crypto/Mod/AosTCP.cp | проверен | 24 / 2 / 0 | 2 | 3s |  |
| Crypto/Mod/Arch.cp | проверен | 0 / 1 / 0 | 3 | 0s |  |
| Crypto/Mod/Base64.cp | проверен | 149 / 27 / 33 | 0 | 42s |  |
| Crypto/Mod/Blowfish.cp | проверен | 363 / 6 / 4 | 5 | 86s |  |
| Crypto/Mod/CAST.cp | проверен | 669 / 18 / 582 | 5 | 474s |  |
| Crypto/Mod/ChaCha20.cp | проверен | 78 / 4 / 110 | 5 | 87s |  |
| Crypto/Mod/Ciphers.cp | проверен | 72 / 11 / 17 | 2 | 24s |  |
| Crypto/Mod/Cnsa.cp | проверен | 33 / 8 / 57 | 1 | 52s |  |
| Crypto/Mod/DES.cp | проверен | 297 / 7 / 2 | 2 | 20s |  |
| Crypto/Mod/DES3.cp | проверен | 81 / 5 / 0 | 2 | 2s |  |
| Crypto/Mod/DiffieHellman.cp | проверен | 14 / 2 / 0 | 2 | 24s |  |
| Crypto/Mod/EC.cp | проверен | 163 / 34 / 55 | 19 | 114s |  |
| Crypto/Mod/ECDSA.cp | проверен | 85 / 9 / 5 | 0 | 9s |  |
| Crypto/Mod/Ed25519.cp | проверен | 225 / 6 / 33 | 0 | 231s |  |
| Crypto/Mod/FieldElement.cp | проверен | 123 / 4 / 0 | 7 | 91s |  |
| Crypto/Mod/FileSync.cp | проверен | 2 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/FileSync__Lin.cp | проверен | 47 / 0 / 5 | 0 | 28s |  |
| Crypto/Mod/FileSync__Win.cp | проверен | 25 / 0 / 2 | 3 | 25s |  |
| Crypto/Mod/Fortuna.cp | проверен | 100 / 37 / 38 | 7 | 99s |  |
| Crypto/Mod/FortunaRng.cp | проверен | 54 / 15 / 143 | 10 | 636s |  |
| Crypto/Mod/Gcm.cp | проверен | 274 / 18 / 140 | 16 | 258s |  |
| Crypto/Mod/HKDF.cp | проверен | 37 / 10 / 7 | 0 | 16s |  |
| Crypto/Mod/HMAC.cp | проверен | 64 / 21 / 5 | 0 | 6s |  |
| Crypto/Mod/Hashes.cp | проверен | 4 / 3 / 0 | 2 | 1s |  |
| Crypto/Mod/IDEA.cp | проверен | 37 / 11 / 136 | 5 | 380s |  |
| Crypto/Mod/KeccakF1600.cp | проверен | 167 / 4 / 7 | 7 | 222s |  |
| Crypto/Mod/KeccakSponge.cp | проверен | 124 / 34 / 6 | 0 | 178s |  |
| Crypto/Mod/LMS.cp | проверен | 327 / 48 / 222 | 16 | 1117s |  |
| Crypto/Mod/MD5.cp | проверен | 41 / 2 / 66 | 3 | 30s |  |
| Crypto/Mod/MLDSA.cp | проверен | 64 / 8 / 206 | 32 | 194s |  |
| Crypto/Mod/MLKEM.cp | проверен | 120 / 54 / 72 | 21 | 383s |  |
| Crypto/Mod/ModExp.cp | проверен | 5 / 2 / 2 | 4 | 29s |  |
| Crypto/Mod/MontAsm.cp | проверен | 9 / 7 / 0 | 3 | 1s |  |
| Crypto/Mod/OcspFetch.cp | проверен | 151 / 7 / 56 | 18 | 302s |  |
| Crypto/Mod/OsRandom.cp | проверен | 2 / 0 / 0 | 0 | 1s |  |
| Crypto/Mod/OsRandom__Lin.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Crypto/Mod/OsRandom__Win.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/PKCS1.cp | проверен | 64 / 15 / 161 | 0 | 74s |  |
| Crypto/Mod/PKCS8.cp | проверен | 207 / 54 / 43 | 3 | 491s |  |
| Crypto/Mod/PSS.cp | проверен | 171 / 9 / 185 | 0 | 279s |  |
| Crypto/Mod/Primes.cp | проверен | 75 / 6 / 36 | 3 | 612s |  |
| Crypto/Mod/RSA.cp | проверен | 180 / 22 / 44 | 0 | 64s |  |
| Crypto/Mod/SHA1.cp | проверен | 0 / 16 / 115 | 5 | 135s |  |
| Crypto/Mod/SHA256.cp | проверен | 16 / 5 / 182 | 2 | 394s |  |
| Crypto/Mod/SHA3.cp | проверен | 68 / 14 / 0 | 0 | 2s |  |
| Crypto/Mod/SHA384.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto/Mod/SHA512.cp | проверен | 292 / 5 / 28 | 0 | 259s |  |
| Crypto/Mod/SLHDSA.cp | проверен | 464 / 65 / 67 | 27 | 289s |  |
| Crypto/Mod/Sha512Sse.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Crypto/Mod/SigState.cp | проверен | 119 / 20 / 3 | 2 | 94s |  |
| Crypto/Mod/TCPServices.cp | проверен | 46 / 10 / 5 | 0 | 14s |  |
| Crypto/Mod/TLS.cp | проверен | 46 / 2 / 875 | 302 | 177s |  |
| Crypto/Mod/TLSPush.cp | проверен | 120 / 28 / 8 | 8 | 33s |  |
| Crypto/Mod/TLSStream.cp | проверен | 10 / 9 / 1 | 2 | 2s |  |
| Crypto/Mod/Utils.cp | проверен | 342 / 122 / 49 | 1 | 243s |  |
| Crypto/Mod/X25519.cp | проверен | 146 / 5 / 13 | 0 | 216s |  |
| Crypto/Mod/X509.cp | проверен | 531 / 19 / 72 | 62 | 308s |  |
| Crypto/Mod/XMSS.cp | проверен | 506 / 32 / 55 | 19 | 311s |  |
| Crypto/Mod64/Arch.cp | проверен | 0 / 2 / 0 | 2 | 1s |  |
| Crypto_dev/Mod/Arch.cp | проверен | 40 / 3 / 26 | 4 | 186s |  |
| Crypto_dev/Mod/BigNumbers.cp | проверен | 83 / 12 / 145 | 8 | 489s |  |
| Crypto_dev/Mod/ChaCha20.cp | проверен | 31 / 4 / 13 | 3 | 2s |  |
| Crypto_dev/Mod/Ciphers.cp | проверен | 166 / 2 / 25 | 0 | 13s |  |
| Crypto_dev/Mod/Cnsa.cp | проверен | 14 / 3 / 8 | 0 | 2s |  |
| Crypto_dev/Mod/DH.cp | проверен | 24 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/EC.cp | проверен | 101 / 4 / 61 | 1 | 11s |  |
| Crypto_dev/Mod/ECDSA.cp | проверен | 72 / 5 / 70 | 2 | 9s |  |
| Crypto_dev/Mod/Ed25519.cp | проверен | 7 / 4 / 10 | 2 | 1s |  |
| Crypto_dev/Mod/FileSync.cp | проверен | 10 / 0 / 12 | 0 | 2s |  |
| Crypto_dev/Mod/Gcm.cp | проверен | 43 / 2 / 4 | 3 | 59s |  |
| Crypto_dev/Mod/HKDF.cp | проверен | 6 / 2 / 1 | 4 | 0s |  |
| Crypto_dev/Mod/HMAC.cp | проверен | 126 / 4 / 1 | 2 | 3s |  |
| Crypto_dev/Mod/Hashes.cp | проверен | 103 / 3 / 46 | 0 | 6s |  |
| Crypto_dev/Mod/HeapHist.cp | проверен | 15 / 11 / 10 | 2 | 38s |  |
| Crypto_dev/Mod/Hosts.cp | проверен | 48 / 33 / 5 | 1 | 63s |  |
| Crypto_dev/Mod/LMS.cp | проверен | 87 / 21 / 382 | 7 | 151s |  |
| Crypto_dev/Mod/LMSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/LMSMoreData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSA.cp | проверен | 98 / 10 / 152 | 14 | 232s |  |
| Crypto_dev/Mod/MLDSACerts.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/MLDSAData.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Crypto_dev/Mod/MLKEM.cp | проверен | 44 / 8 / 49 | 11 | 88s |  |
| Crypto_dev/Mod/MLKEMData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/O35.cp | проверен | 30 / 5 / 193 | 0 | 655s |  |
| Crypto_dev/Mod/O35Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/Ocsp.cp | проверен | 58 / 8 / 35 | 2 | 2068s |  |
| Crypto_dev/Mod/OcspAia.cp | проверен | 78 / 13 / 56 | 28 | 918s |  |
| Crypto_dev/Mod/OcspAiaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OcspChainData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OcspCliData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OcspData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/OsRandom.cp | проверен | 42 / 2 / 3 | 0 | 13s |  |
| Crypto_dev/Mod/PKCS1.cp | проверен | 40 / 2 / 3 | 0 | 2s |  |
| Crypto_dev/Mod/PKCS8.cp | проверен | 164 / 10 / 84 | 14 | 315s |  |
| Crypto_dev/Mod/PKCS8Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/PRF.cp | проверен | 33 / 2 / 2 | 2 | 4s |  |
| Crypto_dev/Mod/PSS.cp | проверен | 35 / 3 / 17 | 2 | 3s |  |
| Crypto_dev/Mod/RSA.cp | проверен | 17 / 0 / 8 | 0 | 4s |  |
| Crypto_dev/Mod/SHA512.cp | проверен | 69 / 3 / 12 | 2 | 19s |  |
| Crypto_dev/Mod/SLHDSA.cp | проверен | 26 / 9 / 39 | 22 | 43s |  |
| Crypto_dev/Mod/SLHDSAData.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Crypto_dev/Mod/SlhCerts.cp | проверен | 161 / 11 / 285 | 1 | 127s |  |
| Crypto_dev/Mod/TLS.cp | проверен | 33 / 2 / 7 | 0 | 10s |  |
| Crypto_dev/Mod/TLS13.cp | проверен | 148 / 2 / 4 | 0 | 131s |  |
| Crypto_dev/Mod/TLS13Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TLSServer.cp | проверен | 21 / 0 / 14 | 0 | 64s |  |
| Crypto_dev/Mod/TLSWeb.cp | проверен | 49 / 5 / 14 | 3 | 81s |  |
| Crypto_dev/Mod/Timing.cp | проверен | 29 / 1 / 9 | 0 | 10s |  |
| Crypto_dev/Mod/TlsMem.cp | проверен | 10 / 7 / 25 | 6 | 140s |  |
| Crypto_dev/Mod/TlsMlDsa.cp | проверен | 51 / 11 / 59 | 7 | 1452s |  |
| Crypto_dev/Mod/TlsMlDsaData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/TlsPush.cp | проверен | 79 / 8 / 206 | 14 | 487s |  |
| Crypto_dev/Mod/TlsResume.cp | проверен | 57 / 14 / 141 | 49 | 681s |  |
| Crypto_dev/Mod/TlsSlh.cp | проверен | 193 / 9 / 110 | 0 | 1988s |  |
| Crypto_dev/Mod/X25519.cp | проверен | 65 / 3 / 5 | 0 | 9s |  |
| Crypto_dev/Mod/X509.cp | проверен | 228 / 12 / 109 | 4 | 84s |  |
| Crypto_dev/Mod/X509Data.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Modern.cp | проверен | 7 / 0 / 10 | 0 | 1s |  |
| Crypto_dev/Mod/X509ModernData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/X509Slh.cp | проверен | 169 / 9 / 50 | 0 | 135s |  |
| Crypto_dev/Mod/X509SlhData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Crypto_dev/Mod/XMSS.cp | проверен | 401 / 39 / 185 | 6 | 476s |  |
| Crypto_dev/Mod/XMSSData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Ctl/Mod/ADODB.cp | проверен | 0 / 0 / 0 | 4 | 12s |  |
| Ctl/Mod/Access9.cp | проверен | 4 / 6 / 11 | 1 | 128s |  |
| Ctl/Mod/C.cp | проверен | 51 / 9 / 22 | 147 | 70s |  |
| Ctl/Mod/DAO36.cp | проверен | 0 / 0 / 0 | 0 | 22s |  |
| Ctl/Mod/Excel9.cp | проверен | 2 / 3 / 0 | 11 | 194s |  |
| Ctl/Mod/Graph9.cp | проверен | 0 / 0 / 0 | 0 | 45s |  |
| Ctl/Mod/MSForms.cp | проверен | 497 / 253 / 24 | 29 | 235s |  |
| Ctl/Mod/Office.cp | проверен | 3 / 4 / 0 | 4 | 49s |  |
| Ctl/Mod/OfficeBinder.cp | проверен | 0 / 0 / 0 | 0 | 5s |  |
| Ctl/Mod/Outlook9.cp | проверен | 27 / 28 / 2 | 21 | 68s |  |
| Ctl/Mod/PowerPoint9.cp | проверен | 0 / 0 / 0 | 0 | 66s |  |
| Ctl/Mod/StdType.cp | проверен | 0 / 0 / 0 | 0 | 4s |  |
| Ctl/Mod/T.cp | проверен | 307 / 38 / 148 | 29 | 303s |  |
| Ctl/Mod/VBIDE.cp | проверен | 8 / 6 / 0 | 4 | 20s |  |
| Ctl/Mod/Word9.cp | проверен | 5 / 8 / 0 | 5 | 147s |  |
| Demo/Mod64/ExternalVariable.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Demo/Mod64/FixCFloatWin.cp | проверен | 15 / 2 / 6 | 3 | 16s |  |
| Demo/Mod64/FixCFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/FixCFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Demo/Mod64/MD5.cp | проверен | 18 / 4 / 70 | 2 | 104s | GUI |
| Demo/Mod64/Parameters.cp | проверен | 12 / 2 / 1 | 0 | 2s | GUI |
| Demo/ModActive/Ants.cp | проверен | 150 / 26 / 341 | 34 | 214s | GUI |
| Demo/ModActive/Barber.cp | проверен | 142 / 11 / 1 | 0 | 8s |  |
| Demo/ModActive/Boring.cp | проверен | 23 / 1 / 7 | 0 | 14s |  |
| Demo/ModActive/Buffer.cp | проверен | 80 / 9 / 0 | 0 | 7s |  |
| Demo/ModActive/Group.cp | проверен | 24 / 5 / 7 | 0 | 7s |  |
| Demo/ModActive/ModuleMonitor.cp | проверен | 106 / 13 / 0 | 0 | 11s |  |
| Demo/ModActive/Philo.cp | проверен | 40 / 3 / 9 | 0 | 13s |  |
| Demo/ModActive/PingPong.cp | проверен | 19 / 5 / 2 | 0 | 23s |  |
| Demo/ModActive/Pipeline.cp | проверен | 53 / 13 / 4 | 0 | 57s |  |
| Demo/ModActive/ReaderWriter.cp | проверен | 58 / 13 / 7 | 0 | 22s |  |
| Demo/ModActive/SelectTimeout.cp | проверен | 25 / 0 / 3 | 0 | 2s |  |
| Demo/ModActive/Sieve.cp | проверен | 21 / 4 / 5 | 0 | 14s |  |
| Demo/ModActive/Support.cp | проверен | 0 / 0 / 3 | 0 | 0s |  |
| Demo/ModActive/WorkerPool.cp | проверен | 39 / 4 / 5 | 0 | 23s |  |
| Demo_dev/Mod/Examples.cp | проверен | 6 / 0 / 3 | 0 | 0s |  |
| Demo_dev/Mod/Gui.cp | проверен | 93 / 8 / 11 | 0 | 14s |  |
| Dev/Mod/AlienTool.cp | проверен | 6 / 5 / 4 | 2 | 53s | GUI |
| Dev/Mod/Analyzer.cp | проверен | 25 / 10 / 13 | 54 | 136s | GUI |
| Dev/Mod/BootLinker.cp | проверен | 12 / 14 / 6 | 3 | 64s |  |
| Dev/Mod/Browser.cp | проверен | 61 / 22 / 11 | 40 | 214s | GUI |
| Dev/Mod/CPB.cp | проверен | 143 / 57 / 329 | 43 | 189s |  |
| Dev/Mod/CPC486.cp | тайм-аут | — |  | > 3600 s |  |
| Dev/Mod/CPCamd64.cp | проверен | 285 / 66 / 418 | 83 | 1432s |  |
| Dev/Mod/CPE.cp | проверен | 132 / 120 / 202 | 34 | 260s |  |
| Dev/Mod/CPH.cp | проверен | 27 / 7 / 6 | 11 | 34s |  |
| Dev/Mod/CPL486.cp | проверен | 215 / 83 / 965 | 11 | 1205s |  |
| Dev/Mod/CPLamd64.cp | тайм-аут | — |  | > 3600 s |  |
| Dev/Mod/CPM.cp | проверен | 98 / 92 / 340 | 12 | 331s | GUI |
| Dev/Mod/CPP.cp | проверен | 154 / 38 / 37 | 27 | 293s |  |
| Dev/Mod/CPS.cp | проверен | 3 / 0 / 3 | 3 | 4s |  |
| Dev/Mod/CPT.cp | проверен | 65 / 17 / 5 | 46 | 124s |  |
| Dev/Mod/CPUnwind.cp | проверен | 28 / 9 / 3 | 0 | 9s |  |
| Dev/Mod/CPV486.cp | проверен | 71 / 15 / 37 | 48 | 481s |  |
| Dev/Mod/CPVamd64.cp | проверен | 73 / 15 / 36 | 50 | 462s |  |
| Dev/Mod/Chmod__Fbsd.cp | проверен | 0 / 1 / 1 | 0 | 0s |  |
| Dev/Mod/Chmod__Lin.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Dev/Mod/Chmod__Nbsd.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Dev/Mod/Chmod__Obsd.cp | проверен | 0 / 1 / 0 | 0 | 1s |  |
| Dev/Mod/Cmds.cp | проверен | 50 / 2 / 16 | 2 | 211s | GUI |
| Dev/Mod/Commanders.cp | проверен | 89 / 15 / 8 | 15 | 169s | GUI |
| Dev/Mod/Compiler.cp | проверен | 5 / 1 / 37 | 24 | 231s | GUI |
| Dev/Mod/Compiler64.cp | проверен | 1 / 1 / 7 | 26 | 112s | GUI |
| Dev/Mod/Debug.cp | проверен | 18 / 11 / 48 | 45 | 131s | GUI |
| Dev/Mod/Decoder386.cp | проверен | 6 / 1 / 2 | 2 | 7s | GUI |
| Dev/Mod/Dependencies.cp | проверен | 63 / 9 / 12 | 80 | 169s | GUI |
| Dev/Mod/HeapSpy.cp | проверен | 13 / 9 / 33 | 23 | 203s | GUI |
| Dev/Mod/Inspector.cp | проверен | 5 / 2 / 13 | 29 | 102s | GUI |
| Dev/Mod/Librarian.cp | проверен | 8 / 7 / 0 | 3 | 9s |  |
| Dev/Mod/LinkChk.cp | проверен | 17 / 11 / 0 | 13 | 77s | GUI |
| Dev/Mod/Linker.cp | проверен | 65 / 59 / 17 | 30 | 173s |  |
| Dev/Mod/Linker1.cp | проверен | 0 / 0 / 1 | 11 | 6s |  |
| Dev/Mod/LnkBase.cp | проверен | 26 / 22 / 305 | 9 | 95s |  |
| Dev/Mod/LnkLoad.cp | проверен | 61 / 63 / 7 | 11 | 56s |  |
| Dev/Mod/LnkLoad64.cp | проверен | 84 / 59 / 16 | 12 | 498s |  |
| Dev/Mod/LnkResources.cp | проверен | 62 / 25 / 22 | 12 | 270s |  |
| Dev/Mod/LnkWriteElf.cp | проверен | 51 / 33 / 14 | 21 | 293s |  |
| Dev/Mod/LnkWriteElf64.cp | проверен | 129 / 175 / 35 | 1 | 262s |  |
| Dev/Mod/LnkWriteElfStatic.cp | проверен | 56 / 40 / 11 | 2 | 46s |  |
| Dev/Mod/LnkWritePe.cp | проверен | 27 / 37 / 5 | 15 | 116s |  |
| Dev/Mod/Markers.cp | проверен | 114 / 31 / 316 | 13 | 258s | GUI |
| Dev/Mod/ModMap.cp | проверен | 12 / 1 / 11 | 2 | 15s |  |
| Dev/Mod/MsgSpy.cp | проверен | 8 / 2 / 0 | 23 | 137s | GUI |
| Dev/Mod/Packer.cp | проверен | 37 / 8 / 14 | 8 | 238s | GUI |
| Dev/Mod/Profiler.cp | проверен | 39 / 26 / 6 | 14 | 112s | GUI |
| Dev/Mod/Profiler__Lin.cp | проверен | 23 / 3 / 33 | 5 | 80s |  |
| Dev/Mod/Profiler__Win.cp | проверен | 0 / 0 / 3 | 0 | 39s |  |
| Dev/Mod/RBrowser.cp | проверен | 21 / 19 / 36 | 14 | 128s | GUI |
| Dev/Mod/References.cp | проверен | 11 / 3 / 18 | 6 | 140s | GUI |
| Dev/Mod/Search.cp | проверен | 10 / 3 / 7 | 8 | 137s | GUI |
| Dev/Mod/Selectors.cp | проверен | 21 / 12 / 6 | 20 | 96s | GUI |
| Dev/Mod/SubTool.cp | проверен | 1 / 0 / 6 | 5 | 91s | GUI |
| Dev/Mod64/Compiler.cp | проверен | 0 / 1 / 0 | 0 | 0s | GUI |
| Dev/Mod64/HeapSpy.cp | проверен | 21 / 21 / 76 | 21 | 162s | GUI |
| Dev/Mod64/Profiler__Win.cp | проверен | 0 / 0 / 6 | 1 | 10s |  |
| Dev_dev/Mod/CCallVar.cp | проверен | 6 / 17 / 0 | 0 | 1s |  |
| Dev_dev/Mod/CFloat.cp | проверен | 4 / 4 / 0 | 5 | 0s |  |
| Dev_dev/Mod/Odc.cp | проверен | 179 / 35 / 42 | 28 | 177s | GUI |
| Dev_dev/Mod/OdcStdTest.cp | проверен | 20 / 2 / 15 | 0 | 43s | GUI |
| Dev_dev/Mod/OdcTest.cp | проверен | 48 / 12 / 8 | 6 | 145s | GUI |
| Dev_dev/Mod/OpenArr.cp | проверен | 32 / 0 / 0 | 22 | 34s |  |
| Dev_dev/Mod/ProfLin.cp | проверен | 51 / 5 / 68 | 4 | 90s |  |
| Dev_dev/Mod/ProfLinBench.cp | проверен | 10 / 0 / 10 | 1 | 43s |  |
| Dev_dev/Mod/ProfMap.cp | проверен | 0 / 0 / 8 | 0 | 2s |  |
| Dev_dev/Mod/PtrInit.cp | проверен | 92 / 0 / 2 | 0 | 4s |  |
| Dev_dev/Mod/PushInt.cp | проверен | 19 / 9 / 5 | 0 | 21s |  |
| Dev_dev/Mod/PushReal.cp | проверен | 5 / 2 / 0 | 2 | 0s |  |
| Dev_dev/Mod/Select.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Mod64/CFloatWin.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Mod64/CFloatWinCrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Mod64/CFloatWinUcrt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Dev_dev/Reject/TasksCtxCopy.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksCtxVar.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Dev_dev/Reject/TasksExclusiveCall.cp | проверен | 1 / 1 / 0 | 0 | 0s |  |
| Fbsd/Mod/Backends.cp | проверен | 81 / 37 / 16 | 15 | 251s | GUI |
| Fbsd/Mod/Clipboard.cp | проверен | 1 / 0 / 0 | 6 | 32s | GUI |
| Fbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Console.cp | проверен | 2 / 0 / 4 | 4 | 1s |  |
| Fbsd/Mod/Dates.cp | проверен | 11 / 3 / 10 | 0 | 0s |  |
| Fbsd/Mod/Dialog.cp | проверен | 51 / 2 / 5 | 19 | 471s | GUI |
| Fbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Env.cp | проверен | 18 / 7 / 5 | 1 | 6s |  |
| Fbsd/Mod/Files.cp | проверен | 202 / 36 / 54 | 34 | 297s |  |
| Fbsd/Mod/Fonts.cp | проверен | 37 / 9 / 13 | 15 | 54s | GUI |
| Fbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Fbsd/Mod/Gui.cp | проверен | 43 / 3 / 9 | 3 | 13s |  |
| Fbsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Init.cp | проверен | 3 / 2 / 1 | 2 | 52s | GUI |
| Fbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 4s |  |
| Fbsd/Mod/IntInit.cp | проверен | 12 / 0 / 0 | 0 | 18s | GUI |
| Fbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Kernel.cp | проверен | 68 / 13 / 29 | 10 | 24s |  |
| Fbsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 1s |  |
| Fbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Fbsd/Mod/Mechanisms.cp | проверен | 307 / 131 / 193 | 3 | 412s | GUI |
| Fbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fbsd/Mod/PackedFiles.cp | проверен | 36 / 20 / 7 | 35 | 132s |  |
| Fbsd/Mod/Ports.cp | проверен | 173 / 39 / 55 | 10 | 481s | GUI |
| Fbsd/Mod/RastersPng.cp | проверен | 42 / 7 / 12 | 4 | 28s | GUI |
| Fbsd/Mod/Registry.cp | проверен | 9 / 3 / 3 | 11 | 12s |  |
| Fbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Fig/Mod/Basic.cp | проверен | 160 / 27 / 1380 | 26 | 434s | GUI |
| Fig/Mod/Cmds.cp | проверен | 105 / 2 / 173 | 36 | 336s | GUI |
| Fig/Mod/Models.cp | проверен | 224 / 78 / 193 | 85 | 368s | GUI |
| Fig/Mod/Points.cp | проверен | 191 / 66 / 43 | 6 | 95s | GUI |
| Fig/Mod/Views.cp | проверен | 169 / 47 / 341 | 27 | 163s | GUI |
| Form/Mod/Cmds.cp | проверен | 42 / 24 / 143 | 16 | 165s | GUI |
| Form/Mod/Controllers.cp | проверен | 404 / 73 / 76 | 30 | 225s | GUI |
| Form/Mod/Gen.cp | проверен | 6 / 0 / 0 | 4 | 6s | GUI |
| Form/Mod/Models.cp | проверен | 280 / 89 / 27 | 0 | 135s | GUI |
| Form/Mod/Views.cp | проверен | 729 / 28 / 82 | 0 | 483s | GUI |
| Gl3d/Mod/Audio.cp | проверен | 0 / 0 / 0 | 3 | 0s |  |
| Gl3d/Mod/AudioSynth.cp | проверен | 7 / 5 / 0 | 9 | 4s |  |
| Gl3d/Mod/Bench.cp | проверен | 0 / 0 / 0 | 4 | 1s |  |
| Gl3d/Mod/City0.cp | проверен | 11 / 25 / 6 | 17 | 43s |  |
| Gl3d/Mod/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Glf.cp | проверен | 0 / 0 / 0 | 20 | 0s |  |
| Gl3d/Mod/Glx.cp | проверен | 0 / 0 / 2 | 1 | 0s |  |
| Gl3d/Mod/Mem.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Gl3d/Mod/Sdl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/Mod/Shader.cp | проверен | 0 / 23 / 9 | 0 | 3s |  |
| Gl3d/Mod/Test.cp | проверен | 8 / 1 / 1 | 3 | 1s |  |
| Gl3d/Mod/Win.cp | проверен | 87 / 28 / 25 | 6 | 189s |  |
| Gl3d/ModActive/City0Gui.cp | проверен | 6 / 2 / 16 | 4 | 56s |  |
| Gl3d/ModActive/Sky.cp | проверен | 5 / 0 / 2 | 2 | 0s |  |
| Gl3d/ModActive/Traffic.cp | проверен | 108 / 53 / 57 | 47 | 290s |  |
| Gl3d/ModActive/TrafficGui.cp | проверен | 0 / 0 / 0 | 15 | 16s |  |
| Gl3d/ModWin/Audio.cp | проверен | 22 / 2 / 2 | 5 | 19s |  |
| Gl3d/ModWin/Gl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/GlRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Gl3d/ModWin/Glf.cp | проверен | 0 / 3 / 0 | 0 | 1s |  |
| Gl3d/ModWin/Glx.cp | проверен | 0 / 0 / 0 | 2 | 7s |  |
| Gl3d/ModWin/Mem.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Gl3d/ModWin/Sdl.cp | проверен | 0 / 0 / 0 | 1 | 7s |  |
| Gl3d/ModWin/Win.cp | проверен | 41 / 3 / 17 | 3 | 34s |  |
| Gl3d_dev/Mod/Audio.cp | проверен | 9 / 2 / 2 | 17 | 1s |  |
| Gl3d_dev/Mod/Egl.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Gl3d_dev/Mod/Shader.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Gl3d_dev/ModActive/Traffic.cp | проверен | 44 / 1 / 96 | 0 | 338s |  |
| Gl3d_dev/ModActive/TrafficHud.cp | проверен | 32 / 37 / 0 | 5 | 18s |  |
| Gl3d_dev/ModWin/Win.cp | проверен | 8 / 0 / 6 | 7 | 12s |  |
| Iface/Mod/Ifaces.cp | проверен | 15 / 1 / 9 | 0 | 9s |  |
| Json/Mod/Api.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Json/Mod/Base.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Json/Mod/Bench.cp | проверен | 9 / 5 / 1 | 3 | 3s |  |
| Json/Mod/Dom.cp | проверен | 40 / 2 / 8 | 18 | 21s |  |
| Json/Mod/Examples.cp | проверен | 24 / 6 / 6 | 8 | 60s |  |
| Json/Mod/Native.cp | проверен | 30 / 17 / 11 | 12 | 103s |  |
| Json/Mod/Test.cp | проверен | 9 / 5 / 1 | 3 | 2s |  |
| Json/Mod/TestDispatch.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Json/Mod/Write.cp | проверен | 93 / 33 / 0 | 23 | 31s |  |
| Kprobe_dev/Mod/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/A.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kprobe_dev/ModActive/B.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Db.cp | проверен | 158 / 180 / 68 | 15 | 162s |  |
| Kv/ModActive/Fault.cp | проверен | 210 / 40 / 6 | 0 | 117s |  |
| Kv/ModActive/Lin.cp | проверен | 21 / 1 / 0 | 2 | 1s |  |
| Kv/ModActive/Pages.cp | проверен | 204 / 35 / 10 | 0 | 286s |  |
| Kv/ModActive/Store.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Kv/ModActive/Tree.cp | проверен | 161 / 55 / 330 | 25 | 263s |  |
| Kv_dev/Mod/Basic.cp | проверен | 135 / 20 / 75 | 3 | 88s |  |
| Kv_dev/Mod/Bench.cp | проверен | 65 / 4 / 43 | 0 | 223s |  |
| Kv_dev/Mod/Crash.cp | проверен | 18 / 4 / 31 | 2 | 91s |  |
| Kv_dev/Mod/Model.cp | проверен | 124 / 30 / 35 | 2 | 118s |  |
| Kv_dev/Mod/Tasks.cp | проверен | 52 / 19 / 30 | 6 | 77s |  |
| Kv_dev/Mod/Tree.cp | проверен | 105 / 2 / 140 | 1 | 799s |  |
| Lin/Mod/Backends.cp | проверен | 108 / 36 / 23 | 4 | 352s | GUI |
| Lin/Mod/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Clipboard.cp | проверен | 84 / 27 / 15 | 3 | 156s | GUI |
| Lin/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Lin/Mod/Console.cp | проверен | 2 / 0 / 4 | 4 | 0s |  |
| Lin/Mod/Dates.cp | проверен | 11 / 3 / 11 | 0 | 1s |  |
| Lin/Mod/Dialog.cp | проверен | 51 / 2 / 7 | 17 | 440s | GUI |
| Lin/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Env.cp | проверен | 18 / 7 / 5 | 1 | 7s |  |
| Lin/Mod/Fenv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/FileDrops.cp | проверен | 2 / 1 / 0 | 2 | 1s | GUI |
| Lin/Mod/Files.cp | проверен | 193 / 32 / 61 | 34 | 321s |  |
| Lin/Mod/Files64.cp | проверен | 165 / 28 / 56 | 32 | 257s |  |
| Lin/Mod/Fonts.cp | проверен | 90 / 9 / 37 | 12 | 142s | GUI |
| Lin/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Gtk3Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk3Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk3Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk3Util.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Lin/Mod/Gtk4Bootstrap.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Lin/Mod/Gtk4Files.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4IO.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Print.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gtk4Util.cp | проверен | 0 / 0 / 0 | 4 | 0s |  |
| Lin/Mod/Gtk4X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Gui.cp | проверен | 46 / 3 / 9 | 1 | 12s |  |
| Lin/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Init.cp | проверен | 3 / 2 / 1 | 2 | 44s | GUI |
| Lin/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 6s |  |
| Lin/Mod/IntInit.cp | проверен | 12 / 0 / 0 | 0 | 16s | GUI |
| Lin/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Kernel.cp | проверен | 90 / 13 / 32 | 11 | 28s |  |
| Lin/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 2s |  |
| Lin/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/Mod/Mechanisms.cp | проверен | 199 / 101 / 346 | 2 | 473s | GUI |
| Lin/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/PackedFiles.cp | проверен | 36 / 20 / 7 | 35 | 133s |  |
| Lin/Mod/Ports.cp | проверен | 155 / 13 / 342 | 6 | 300s | GUI |
| Lin/Mod/PrintPorts.cp | проверен | 183 / 42 / 102 | 0 | 120s | GUI |
| Lin/Mod/Printers.cp | проверен | 55 / 16 / 66 | 6 | 266s | GUI |
| Lin/Mod/RastersPng.cp | проверен | 46 / 7 / 12 | 4 | 41s | GUI |
| Lin/Mod/Registry.cp | проверен | 10 / 2 / 4 | 11 | 15s |  |
| Lin/Mod/Rt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod/X11.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Backends.cp | проверен | 108 / 36 / 23 | 4 | 287s | GUI |
| Lin/Mod64/Cairo.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/CairoPango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64/Files.cp | проверен | 178 / 33 / 87 | 34 | 263s |  |
| Lin/Mod64/Files64.cp | проверен | 165 / 30 / 54 | 32 | 277s |  |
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
| Lin/Mod64/Kernel.cp | проверен | 111 / 22 / 38 | 10 | 66s |  |
| Lin/Mod64/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/Mod64Active/Kernel.cp | проверен | 120 / 35 / 44 | 16 | 104s |  |
| Lin/Mod64Active/Os.cp | проверен | 50 / 5 / 44 | 11 | 34s |  |
| Lin/ModActive/Console.cp | проверен | 61 / 29 / 12 | 9 | 32s |  |
| Lin/ModActive/Init.cp | проверен | 3 / 2 / 1 | 2 | 46s | GUI |
| Lin/ModActive/Kernel.cp | проверен | 99 / 26 / 38 | 17 | 62s |  |
| Lin/ModActive/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin/ModActive/Os.cp | проверен | 43 / 5 / 51 | 11 | 29s |  |
| Lin/ModActive/Pace.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Lin/ModActive/Threads.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Lin_dev/Mod/Files.cp | проверен | 117 / 3 / 40 | 2 | 244s |  |
| Lin_dev/Mod/ForeignNew.cp | проверен | 11 / 2 / 0 | 1 | 7s |  |
| Lin_dev/Mod/SigTerm.cp | проверен | 0 / 0 / 4 | 0 | 0s |  |
| Lin_dev/Mod/TrapChain.cp | проверен | 0 / 12 / 0 | 0 | 2s |  |
| Lin_dev/Mod/WaylandProbe.cp | проверен | 0 / 0 / 2 | 4 | 2s | GUI |
| Mdi/Mod/Config.cp | проверен | 24 / 0 / 0 | 0 | 81s |  |
| Mdi/Mod/Init.cp | проверен | 4 / 0 / 0 | 0 | 35s |  |
| Mdi/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Mdi/Mod/Menus.cp | проверен | 4 / 8 / 28 | 57 | 291s | GUI |
| Mdi/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 27s | GUI |
| Mdi/Mod64/Config.cp | проверен | 24 / 0 / 0 | 0 | 78s |  |
| Mdi/Mod64/Init.cp | проверен | 4 / 0 / 0 | 0 | 46s |  |
| Mdi/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Mdi/Mod64/Menus.cp | проверен | 9 / 9 / 14 | 58 | 267s | GUI |
| Mdi/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 1 | 31s | GUI |
| Nbsd/Mod/Backends.cp | проверен | 81 / 37 / 16 | 15 | 254s | GUI |
| Nbsd/Mod/Clipboard.cp | проверен | 1 / 0 / 0 | 6 | 31s | GUI |
| Nbsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Console.cp | проверен | 2 / 0 / 4 | 4 | 1s |  |
| Nbsd/Mod/Dates.cp | проверен | 11 / 3 / 10 | 0 | 1s |  |
| Nbsd/Mod/Dialog.cp | проверен | 51 / 2 / 5 | 19 | 504s | GUI |
| Nbsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Env.cp | проверен | 18 / 7 / 5 | 1 | 6s |  |
| Nbsd/Mod/Files.cp | проверен | 197 / 35 / 50 | 34 | 299s |  |
| Nbsd/Mod/Files64.cp | проверен | 158 / 25 / 46 | 32 | 189s |  |
| Nbsd/Mod/Fonts.cp | проверен | 37 / 9 / 13 | 15 | 56s | GUI |
| Nbsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Nbsd/Mod/Gui.cp | проверен | 43 / 3 / 9 | 3 | 13s |  |
| Nbsd/Mod/Init.cp | проверен | 3 / 2 / 1 | 2 | 49s | GUI |
| Nbsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 4s |  |
| Nbsd/Mod/IntInit.cp | проверен | 12 / 0 / 0 | 0 | 18s | GUI |
| Nbsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Kernel.cp | проверен | 66 / 13 / 31 | 10 | 25s |  |
| Nbsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 1s |  |
| Nbsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Nbsd/Mod/Mechanisms.cp | проверен | 307 / 131 / 193 | 3 | 424s | GUI |
| Nbsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Nbsd/Mod/PackedFiles.cp | проверен | 36 / 20 / 7 | 35 | 134s |  |
| Nbsd/Mod/Ports.cp | проверен | 173 / 39 / 55 | 10 | 495s | GUI |
| Nbsd/Mod/RastersPng.cp | проверен | 42 / 7 / 12 | 4 | 29s | GUI |
| Nbsd/Mod/Registry.cp | проверен | 9 / 3 / 3 | 11 | 12s |  |
| Nbsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Backends.cp | проверен | 81 / 37 / 16 | 15 | 259s | GUI |
| Obsd/Mod/Clipboard.cp | проверен | 1 / 0 / 0 | 6 | 34s | GUI |
| Obsd/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Console.cp | проверен | 2 / 0 / 4 | 4 | 0s |  |
| Obsd/Mod/Dates.cp | проверен | 11 / 3 / 10 | 0 | 1s |  |
| Obsd/Mod/Dialog.cp | проверен | 51 / 2 / 5 | 19 | 508s | GUI |
| Obsd/Mod/Dl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Env.cp | проверен | 18 / 7 / 5 | 1 | 6s |  |
| Obsd/Mod/Files.cp | проверен | 192 / 35 / 55 | 34 | 295s |  |
| Obsd/Mod/Files64.cp | проверен | 158 / 26 / 45 | 32 | 191s |  |
| Obsd/Mod/Fonts.cp | проверен | 37 / 9 / 13 | 15 | 56s | GUI |
| Obsd/Mod/GdkPixbuf.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GLib.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2GObject.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gdk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Gtk.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Keysyms.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Gtk2Pango.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Gtk2Util.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obsd/Mod/Gui.cp | проверен | 43 / 3 / 9 | 3 | 13s |  |
| Obsd/Mod/Iconv.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Init.cp | проверен | 3 / 2 / 1 | 2 | 53s | GUI |
| Obsd/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 4s |  |
| Obsd/Mod/IntInit.cp | проверен | 12 / 0 / 0 | 0 | 17s | GUI |
| Obsd/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Ioctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Kernel.cp | проверен | 66 / 13 / 31 | 11 | 65s |  |
| Obsd/Mod/Lang.cp | проверен | 2 / 1 / 2 | 3 | 2s |  |
| Obsd/Mod/LibW.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Libc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Obsd/Mod/Mechanisms.cp | проверен | 307 / 131 / 193 | 3 | 434s | GUI |
| Obsd/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obsd/Mod/PackedFiles.cp | проверен | 36 / 20 / 7 | 35 | 135s |  |
| Obsd/Mod/Ports.cp | проверен | 173 / 39 / 55 | 10 | 502s | GUI |
| Obsd/Mod/RastersPng.cp | проверен | 42 / 7 / 12 | 4 | 28s | GUI |
| Obsd/Mod/Registry.cp | проверен | 9 / 3 / 3 | 11 | 12s |  |
| Obsd/Mod/Termios.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Obx/Mod/Actions.cp | проверен | 12 / 2 / 12 | 1 | 51s | GUI |
| Obx/Mod/Address0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Address1.cp | проверен | 0 / 1 / 2 | 0 | 1s | GUI |
| Obx/Mod/Address2.cp | проверен | 5 / 0 / 1 | 0 | 1s | GUI |
| Obx/Mod/Ascii.cp | проверен | 63 / 28 / 4 | 1 | 49s | GUI |
| Obx/Mod/BlackBox.cp | проверен | 352 / 27 / 5 | 17 | 64s | GUI |
| Obx/Mod/Buttons.cp | проверен | 588 / 18 / 602 | 0 | 370s | GUI |
| Obx/Mod/Calc.cp | проверен | 115 / 32 / 1406 | 5 | 281s | GUI |
| Obx/Mod/Caps.cp | проверен | 12 / 0 / 11 | 0 | 3s | GUI |
| Obx/Mod/Cas0.cp | проверен | 24 / 4 / 12 | 0 | 9s |  |
| Obx/Mod/Cas1.cp | проверен | 74 / 1 / 80 | 0 | 61s |  |
| Obx/Mod/Cas2.cp | проверен | 19 / 5 / 24 | 0 | 13s |  |
| Obx/Mod/Comparables.cp | проверен | 0 / 0 / 20 | 0 | 1s |  |
| Obx/Mod/Config.cp | проверен | 2 / 0 / 0 | 0 | 3s | GUI |
| Obx/Mod/ContIter.cp | проверен | 5 / 0 / 1 | 0 | 5s | GUI |
| Obx/Mod/ControlShifter.cp | проверен | 5 / 0 / 2 | 0 | 1s | GUI |
| Obx/Mod/Controls.cp | проверен | 157 / 5 / 0 | 0 | 32s | GUI |
| Obx/Mod/Conv.cp | проверен | 4 / 0 / 12 | 0 | 6s | GUI |
| Obx/Mod/Count0.cp | проверен | 8 / 0 / 6 | 0 | 4s | GUI |
| Obx/Mod/Count1.cp | проверен | 3 / 0 / 4 | 0 | 4s | GUI |
| Obx/Mod/Ctrls.cp | проверен | 88 / 24 / 563 | 7 | 290s | GUI |
| Obx/Mod/Cubes.cp | проверен | 399 / 3 / 4 | 1 | 213s | GUI |
| Obx/Mod/Db.cp | проверен | 11 / 1 / 4 | 1 | 3s | GUI |
| Obx/Mod/Dialog.cp | проверен | 137 / 9 / 3 | 0 | 270s |  |
| Obx/Mod/Fact.cp | проверен | 51 / 5 / 34 | 0 | 24s | GUI |
| Obx/Mod/FileTree.cp | проверен | 5 / 6 / 36 | 2 | 43s | GUI |
| Obx/Mod/FldCtrls.cp | проверен | 1639 / 42 / 7 | 1 | 296s | GUI |
| Obx/Mod/Graphs.cp | проверен | 808 / 16 / 71 | 0 | 249s | GUI |
| Obx/Mod/Hello0.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/Hello1.cp | проверен | 0 / 1 / 2 | 0 | 1s | GUI |
| Obx/Mod/LabelLister.cp | проверен | 4 / 0 / 3 | 0 | 4s | GUI |
| Obx/Mod/Lines.cp | проверен | 1153 / 18 / 28 | 0 | 129s | GUI |
| Obx/Mod/Links.cp | проверен | 4 / 10 / 17 | 1 | 38s | GUI |
| Obx/Mod/Lookup0.cp | проверен | 7 / 0 / 9 | 0 | 3s | GUI |
| Obx/Mod/Lookup1.cp | проверен | 8 / 0 / 12 | 0 | 4s | GUI |
| Obx/Mod/MMerge.cp | проверен | 32 / 14 / 16 | 2 | 178s | GUI |
| Obx/Mod/Omosi.cp | проверен | 177 / 87 / 6 | 9 | 208s | GUI |
| Obx/Mod/Open0.cp | проверен | 6 / 0 / 1 | 0 | 2s | GUI |
| Obx/Mod/Open1.cp | проверен | 6 / 0 / 1 | 1 | 3s | GUI |
| Obx/Mod/Orders.cp | проверен | 53 / 18 / 48 | 1 | 215s | GUI |
| Obx/Mod/PDBRep0.cp | проверен | 0 / 1 / 4 | 0 | 1s | GUI |
| Obx/Mod/PDBRep1.cp | проверен | 3 / 1 / 10 | 0 | 3s | GUI |
| Obx/Mod/PDBRep2.cp | проверен | 0 / 2 / 5 | 0 | 2s | GUI |
| Obx/Mod/PDBRep3.cp | проверен | 2 / 4 / 14 | 0 | 9s | GUI |
| Obx/Mod/PDBRep4.cp | проверен | 0 / 0 / 0 | 1 | 0s | GUI |
| Obx/Mod/ParCmd.cp | проверен | 10 / 0 / 6 | 0 | 8s | GUI |
| Obx/Mod/Patterns.cp | проверен | 127 / 6 / 4 | 0 | 4s | GUI |
| Obx/Mod/PhoneDB.cp | проверен | 12 / 1 / 0 | 0 | 1s |  |
| Obx/Mod/PhoneUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod/PhoneUI1.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Obx/Mod/Pi.cp | проверен | 6 / 0 / 8 | 0 | 1s |  |
| Obx/Mod/Points.cp | проверен | 221 / 26 / 15 | 0 | 13s |  |
| Obx/Mod/Printables.cp | проверен | 0 / 0 / 8 | 0 | 0s |  |
| Obx/Mod/Random.cp | проверен | 3 / 1 / 0 | 0 | 0s |  |
| Obx/Mod/RatCalc.cp | проверен | 63 / 15 / 24 | 12 | 243s | GUI |
| Obx/Mod/Sample.cp | проверен | 3 / 3 / 0 | 0 | 1s |  |
| Obx/Mod/Scroll.cp | проверен | 1687 / 39 / 27 | 0 | 283s | GUI |
| Obx/Mod/Stores.cp | проверен | 90 / 14 / 4 | 0 | 46s |  |
| Obx/Mod/Sun.cp | проверен | 65 / 30 / 0 | 6 | 20s |  |
| Obx/Mod/TabViews.cp | проверен | 23 / 7 / 16 | 1 | 19s | GUI |
| Obx/Mod/Tabs.cp | проверен | 3 / 2 / 6 | 1 | 28s | GUI |
| Obx/Mod/Tickers.cp | проверен | 207 / 31 / 18 | 0 | 84s | GUI |
| Obx/Mod/Trap.cp | проверен | 0 / 0 / 2 | 0 | 1s | GUI |
| Obx/Mod/Twins.cp | проверен | 1188 / 130 / 14 | 0 | 178s | GUI |
| Obx/Mod/UnitConv.cp | проверен | 9 / 3 / 0 | 0 | 3s | GUI |
| Obx/Mod/Views0.cp | проверен | 2 / 2 / 0 | 0 | 0s | GUI |
| Obx/Mod/Views1.cp | проверен | 46 / 2 / 0 | 0 | 1s | GUI |
| Obx/Mod/Views10.cp | проверен | 308 / 4 / 0 | 0 | 12s | GUI |
| Obx/Mod/Views11.cp | проверен | 341 / 5 / 0 | 0 | 16s | GUI |
| Obx/Mod/Views12.cp | проверен | 373 / 8 / 2 | 0 | 20s | GUI |
| Obx/Mod/Views13.cp | проверен | 251 / 11 / 2 | 0 | 15s | GUI |
| Obx/Mod/Views14.cp | проверен | 189 / 17 / 1 | 1 | 14s | GUI |
| Obx/Mod/Views2.cp | проверен | 180 / 2 / 0 | 0 | 5s | GUI |
| Obx/Mod/Views3.cp | проверен | 202 / 2 / 0 | 0 | 5s | GUI |
| Obx/Mod/Views4.cp | проверен | 279 / 2 / 0 | 0 | 8s | GUI |
| Obx/Mod/Views5.cp | проверен | 1217 / 9 / 23 | 0 | 121s | GUI |
| Obx/Mod/Views6.cp | проверен | 1489 / 9 / 24 | 0 | 162s | GUI |
| Obx/Mod/Visitor.cp | проверен | 20 / 11 / 0 | 0 | 2s |  |
| Obx/Mod/Wrappers.cp | проверен | 101 / 10 / 0 | 0 | 40s | GUI |
| Obx/Mod64Active/Actor12.cp | проверен | 14 / 5 / 9 | 0 | 3s |  |
| Obx/Mod64Active/Actor13.cp | проверен | 35 / 1 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Actor14.cp | проверен | 146 / 11 / 6 | 0 | 4s |  |
| Obx/Mod64Active/Actor15.cp | проверен | 54 / 23 / 54 | 2 | 18s |  |
| Obx/Mod64Active/Actor16.cp | проверен | 2930 / 648 / 97 | 0 | 1168s |  |
| Obx/Mod64Active/Ants.cp | проверен | 17 / 6 / 400 | 14 | 185s |  |
| Obx/Mod64Active/AntsNode.cp | проверен | 67 / 21 / 38 | 18 | 216s |  |
| Obx/Mod64Active/AntsView.cp | проверен | 134 / 16 / 17 | 16 | 735s | GUI |
| Obx/Mod64Active/Bank0.cp | проверен | 10 / 1 / 6 | 0 | 0s |  |
| Obx/Mod64Active/Bank1.cp | проверен | 39 / 11 / 3 | 0 | 6s |  |
| Obx/Mod64Active/Bank2.cp | проверен | 43 / 9 / 16 | 0 | 3s |  |
| Obx/Mod64Active/Bank3.cp | проверен | 30 / 4 / 3 | 0 | 0s |  |
| Obx/Mod64Active/Bank4.cp | проверен | 47 / 10 / 19 | 0 | 5s |  |
| Obx/Mod64Active/Bank5.cp | проверен | 55 / 9 / 7 | 0 | 29s |  |
| Obx/Mod64Active/Bank6.cp | проверен | 20 / 0 / 11 | 0 | 20s |  |
| Obx/Mod64Active/BankCtx.cp | проверен | 89 / 5 / 5 | 0 | 3s |  |
| Obx/Mod64Active/BufCtx.cp | проверен | 319 / 29 / 4 | 0 | 61s |  |
| Obx/Mod64Active/Chan0.cp | проверен | 14 / 4 / 3 | 0 | 6s |  |
| Obx/Mod64Active/Chan1.cp | проверен | 22 / 4 / 3 | 0 | 5s |  |
| Obx/Mod64Active/Chan2.cp | проверен | 12 / 4 / 3 | 0 | 8s |  |
| Obx/Mod64Active/City.cp | проверен | 1 / 12 / 766 | 55 | 188s |  |
| Obx/Mod64Active/CityMap.cp | проверен | 100 / 57 / 194 | 2 | 224s |  |
| Obx/Mod64Active/CityView.cp | проверен | 203 / 7 / 39 | 2 | 240s | GUI |
| Obx/Mod64Active/Computon.cp | проверен | 13 / 1 / 3 | 0 | 2s |  |
| Obx/Mod64Active/DownChan.cp | проверен | 52 / 0 / 9 | 0 | 33s |  |
| Obx/Mod64Active/DownCtx.cp | проверен | 92 / 5 / 5 | 0 | 18s |  |
| Obx/Mod64Active/Event0.cp | проверен | 43 / 2 / 5 | 0 | 5s |  |
| Obx/Mod64Active/Event1.cp | проверен | 101 / 17 / 26 | 0 | 43s |  |
| Obx/Mod64Active/Event2.cp | проверен | 49 / 8 / 20 | 0 | 14s |  |
| Obx/Mod64Active/Event3.cp | проверен | 55 / 10 / 4 | 0 | 15s |  |
| Obx/Mod64Active/Event4.cp | проверен | 33 / 1 / 11 | 0 | 5s |  |
| Obx/Mod64Active/Event5.cp | проверен | 116 / 28 / 7 | 1 | 57s |  |
| Obx/Mod64Active/File.cp | проверен | 9 / 0 / 0 | 4 | 0s |  |
| Obx/Mod64Active/Kv0.cp | проверен | 0 / 6 / 1 | 2 | 3s |  |
| Obx/Mod64Active/Kv1.cp | проверен | 37 / 14 / 28 | 2 | 92s |  |
| Obx/Mod64Active/Kv2.cp | проверен | 5 / 9 / 18 | 2 | 11s |  |
| Obx/Mod64Active/Life.cp | проверен | 96 / 49 / 7 | 27 | 190s |  |
| Obx/Mod64Active/LifeView.cp | проверен | 178 / 9 / 34 | 1 | 102s | GUI |
| Obx/Mod64Active/Once.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Obx/Mod64Active/PipeCtx.cp | проверен | 54 / 6 / 9 | 0 | 59s |  |
| Obx/Mod64Active/Proto0.cp | проверен | 6 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Restart.cp | проверен | 8 / 1 / 5 | 1 | 1s |  |
| Obx/Mod64Active/Select0.cp | проверен | 12 / 1 / 5 | 0 | 1s |  |
| Obx/Mod64Active/Stm0.cp | проверен | 19 / 6 / 10 | 0 | 1s |  |
| Obx/Mod64Active/Stm1.cp | проверен | 7 / 5 / 5 | 0 | 0s |  |
| Obx/Mod64Active/Stm2.cp | проверен | 24 / 4 / 11 | 0 | 7s |  |
| Obx/Mod64Active/Tasks0.cp | проверен | 3 / 1 / 1 | 0 | 1s |  |
| Obx/Mod64Active/Tasks1.cp | проверен | 2 / 0 / 1 | 0 | 0s |  |
| Obx/Mod64Active/Tasks2.cp | проверен | 121 / 11 / 1 | 0 | 10s |  |
| Obx/Mod64Active/Tasks3.cp | проверен | 15 / 0 / 3 | 0 | 4s |  |
| Obx/Mod64Active/Tasks4.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Obx/Mod64Active/Traffic.cp | проверен | 53 / 47 / 754 | 53 | 388s |  |
| Obx/Mod64Active/TrafficBld.cp | проверен | 20 / 14 / 0 | 1 | 15s |  |
| Obx/Mod64Active/TrafficBus.cp | проверен | 26 / 20 / 6 | 2 | 54s |  |
| Obx/Mod64Active/TrafficCity.cp | проверен | 54 / 39 / 138 | 28 | 378s |  |
| Obx/Mod64Active/TrafficDem.cp | проверен | 35 / 16 / 33 | 1 | 24s |  |
| Obx/Mod64Active/TrafficLc.cp | проверен | 16 / 17 / 0 | 1 | 18s |  |
| Obx/Mod64Active/TrafficMap.cp | проверен | 128 / 30 / 413 | 4 | 132s |  |
| Obx/Mod64Active/TrafficPed.cp | проверен | 137 / 113 / 11 | 9 | 411s |  |
| Obx/Mod64Active/TrafficView.cp | проверен | 251 / 19 / 19 | 2 | 196s | GUI |
| Obx/Mod64Active/WebApp.cp | проверен | 63 / 8 / 42 | 0 | 21s |  |
| Obx/Mod64Active/WebElm.cp | проверен | 350 / 8 / 9 | 1 | 49s |  |
| Obx/Mod64Active/WebForm.cp | проверен | 71 / 0 / 3 | 0 | 158s |  |
| Obx/Mod64Active/WebFormWin.cp | проверен | 58 / 17 / 8 | 24 | 145s | GUI |
| Obx/Mod64Active/WebMulti.cp | проверен | 119 / 6 / 9 | 0 | 284s |  |
| Obx/Mod64Active/Work0.cp | проверен | 0 / 0 / 2 | 1 | 0s |  |
| Obx_dev/Mod/Ifaces.cp | проверен | 37 / 28 / 3 | 0 | 2s |  |
| Obx_dev/Mod/IfacesUnload.cp | проверен | 1 / 0 / 2 | 0 | 0s |  |
| Obx_dev/Mod/Sun.cp | проверен | 0 / 2 / 0 | 8 | 0s |  |
| Obx_dev/Mod/Visitor.cp | проверен | 27 / 14 / 2 | 0 | 2s |  |
| Obx_dev/Mod64/Ants.cp | проверен | 108 / 8 / 28 | 21 | 459s |  |
| Obx_dev/Mod64/AntsGui.cp | проверен | 3 / 0 / 1 | 7 | 1s |  |
| Obx_dev/Mod64/City.cp | проверен | 4 / 17 / 11 | 22 | 110s |  |
| Obx_dev/Mod64/CityFile.cp | проверен | 7 / 0 / 5 | 0 | 1s |  |
| Obx_dev/Mod64/CityGui.cp | проверен | 3 / 0 / 3 | 3 | 2s |  |
| Obx_dev/Mod64/CityMap.cp | проверен | 57 / 27 / 82 | 16 | 522s |  |
| Obx_dev/Mod64/CitySnap.cp | проверен | 32 / 29 / 12 | 8 | 322s |  |
| Obx_dev/Mod64/Events.cp | проверен | 9 / 0 / 0 | 0 | 0s |  |
| Obx_dev/Mod64/Life.cp | проверен | 78 / 10 / 71 | 6 | 231s |  |
| Obx_dev/Mod64/LifeFile.cp | проверен | 6 / 0 / 3 | 0 | 14s |  |
| Obx_dev/Mod64/LifeGui.cp | проверен | 1 / 0 / 1 | 2 | 0s |  |
| Obx_dev/Mod64/LifeNet.cp | проверен | 6 / 3 / 0 | 9 | 43s |  |
| Obx_dev/Mod64/LifeSnap.cp | проверен | 3 / 2 / 0 | 4 | 36s |  |
| Obx_dev/Mod64/Traffic.cp | проверен | 93 / 4 / 166 | 43 | 859s |  |
| Obx_dev/Mod64/TrafficCity.cp | проверен | 11 / 1 / 22 | 6 | 363s |  |
| Obx_dev/Mod64/TrafficCityFile.cp | проверен | 2 / 0 / 6 | 0 | 1s |  |
| Obx_dev/Mod64/TrafficGui.cp | проверен | 1 / 0 / 1 | 2 | 0s |  |
| Obx_dev/Mod64/TrafficTransit.cp | проверен | 62 / 22 / 114 | 25 | 375s |  |
| Obx_dev/Mod64/WebApp.cp | проверен | 11 / 7 / 17 | 3 | 57s |  |
| Obx_dev/Mod64/WebElm.cp | проверен | 45 / 11 / 36 | 3 | 158s |  |
| Obx_dev/Mod64/WebForm.cp | проверен | 45 / 11 / 36 | 5 | 177s |  |
| Obx_dev/Mod64/WebFormWin.cp | проверен | 89 / 7 / 46 | 0 | 40s | GUI |
| Obx_dev/Mod64/WebFormWinGui.cp | проверен | 4 / 8 / 5 | 4 | 12s | GUI |
| Obx_dev/Mod64/WebMulti.cp | проверен | 45 / 11 / 36 | 5 | 177s |  |
| Ole/Mod/Client.cp | проверен | 15 / 6 / 64 | 88 | 367s | GUI |
| Ole/Mod/Data.cp | проверен | 106 / 31 / 99 | 27 | 503s | GUI |
| Ole/Mod/Server.cp | проверен | 17 / 1 / 4 | 80 | 221s | GUI |
| Ole/Mod/Storage.cp | проверен | 171 / 56 / 2 | 8 | 60s | GUI |
| Ole/Mod/Views.cp | проверен | 3 / 1 / 0 | 2 | 26s | GUI |
| Ole/Mod/Windows.cp | проверен | 1 / 4 / 0 | 0 | 13s | GUI |
| Paket/Mod/Controller.cp | проверен | 2 / 0 / 5 | 2 | 4s | GUI |
| Paket/Mod/Decode.cp | проверен | 2 / 0 / 1 | 2 | 5s | GUI |
| Paket/Mod/Feed.cp | проверен | 4 / 0 / 2 | 0 | 1s |  |
| Paket/Mod/Files.cp | проверен | 6 / 3 / 2 | 3 | 7s | GUI |
| Paket/Mod/Http.cp | проверен | 138 / 16 / 2 | 5 | 141s | GUI |
| Paket/Mod/Model.cp | проверен | 9 / 5 / 2 | 1 | 3s |  |
| Paket/Mod/Reader.cp | проверен | 5 / 0 / 26 | 0 | 157s |  |
| Paket/Mod/View.cp | проверен | 6 / 2 / 1 | 2 | 39s | GUI |
| Raft/ModActive/Core.cp | проверен | 230 / 54 / 312 | 31 | 383s |  |
| Raft/ModActive/KvStorage.cp | проверен | 72 / 38 / 217 | 3 | 118s |  |
| Raft/ModActive/Sm.cp | проверен | 138 / 33 / 153 | 0 | 341s |  |
| Raft/ModActive/Storage.cp | проверен | 69 / 13 / 0 | 0 | 19s |  |
| Raft/ModActive/VLog.cp | проверен | 172 / 37 / 6 | 6 | 105s |  |
| Raft/ModActive/VMembers.cp | проверен | 339 / 36 / 262 | 15 | 1368s |  |
| Raft/ModActive/VNode.cp | проверен | 247 / 35 / 69 | 21 | 384s |  |
| Raft/ModActive/VNodeTcp.cp | проверен | 188 / 30 / 63 | 14 | 500s |  |
| Raft/ModActive/VStore.cp | проверен | 546 / 34 / 14 | 9 | 134s |  |
| Raft_dev/Mod/Bench.cp | проверен | 23 / 5 / 6 | 7 | 44s |  |
| Raft_dev/Mod/Core.cp | проверен | 52 / 6 / 43 | 1 | 125s |  |
| Raft_dev/Mod/Sim.cp | проверен | 134 / 29 / 137 | 128 | 236s |  |
| Raft_dev/Mod/VLog.cp | проверен | 180 / 5 / 18 | 6 | 705s |  |
| Raft_dev/Mod/VMembers.cp | проверен | 24 / 3 / 217 | 7 | 140s |  |
| Raft_dev/Mod/VNet.cp | проверен | 17 / 11 / 1 | 12 | 23s |  |
| Raft_dev/Mod/VNode.cp | проверен | 480 / 16 / 9 | 23 | 176s |  |
| Raft_dev/Mod/VNodeTcp.cp | проверен | 116 / 24 / 12 | 42 | 140s |  |
| Raft_dev/Mod/VPort.cp | проверен | 413 / 24 / 13 | 18 | 200s |  |
| Raft_dev/Mod/VSim.cp | проверен | 0 / 0 / 0 | 80 | 0s |  |
| Robust/Mod64Active/Parallel.cp | проверен | 6 / 4 / 4 | 0 | 2s |  |
| Robust_dev/Mod64/Client.cp | проверен | 38 / 4 / 5 | 0 | 17s |  |
| Robust_dev/Mod64/Parallel.cp | проверен | 10 / 0 / 10 | 0 | 7s |  |
| Sql/Mod/Browser.cp | проверен | 22 / 8 / 10 | 0 | 33s | GUI |
| Sql/Mod/Controls.cp | проверен | 77 / 17 / 676 | 41 | 199s | GUI |
| Sql/Mod/DB.cp | заблокирован | a VAR argument must be a variable designator |  |  |  |
| Sql/Mod/Drivers.cp | проверен | 33 / 10 / 1 | 0 | 5s |  |
| Sql/Mod/ObxDB.cp | проверен | 42 / 29 / 0 | 0 | 6s |  |
| Sql/Mod/ObxExt.cp | проверен | 1 / 16 / 0 | 0 | 1s |  |
| Sql/Mod/ObxGen.cp | проверен | 44 / 20 / 32 | 0 | 83s | GUI |
| Sql/Mod/ObxInit.cp | проверен | 42 / 0 / 0 | 0 | 1s |  |
| Sql/Mod/ObxNets.cp | проверен | 22 / 3 / 22 | 1 | 24s |  |
| Sql/Mod/ObxTab.cp | проверен | 15 / 0 / 7 | 1 | 46s | GUI |
| Sql/Mod/ObxUI.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Sql/Mod/ObxViews.cp | проверен | 1043 / 58 / 8 | 3 | 267s | GUI |
| Std/Mod/Api.cp | проверен | 56 / 11 / 112 | 5 | 440s | GUI |
| Std/Mod/CFrames.cp | проверен | 19 / 8 / 2 | 0 | 4s | GUI |
| Std/Mod/Clocks.cp | проверен | 104 / 18 / 33 | 0 | 60s | GUI |
| Std/Mod/Cmds.cp | проверен | 60 / 22 / 439 | 34 | 601s | GUI |
| Std/Mod/Coder.cp | проверен | 24 / 3 / 7 | 39 | 134s | GUI |
| Std/Mod/ColorDialog.cp | проверен | 45 / 19 / 0 | 3 | 62s | GUI |
| Std/Mod/Config.cp | проверен | 34 / 0 / 80 | 0 | 135s | GUI |
| Std/Mod/Debug.cp | проверен | 22 / 5 / 47 | 12 | 91s | GUI |
| Std/Mod/Dialog.cp | проверен | 53 / 21 / 290 | 2 | 283s | GUI |
| Std/Mod/Documents.cp | проверен | 291 / 116 / 650 | 91 | 332s | GUI |
| Std/Mod/FilesBrowser.cp | проверен | 163 / 24 / 114 | 40 | 241s | GUI |
| Std/Mod/Folds.cp | проверен | 76 / 55 / 184 | 36 | 302s | GUI |
| Std/Mod/Grids.cp | проверен | 78 / 38 / 795 | 62 | 425s | GUI |
| Std/Mod/Headers.cp | проверен | 250 / 14 / 386 | 11 | 319s | GUI |
| Std/Mod/Inflate.cp | проверен | 400 / 35 / 11 | 16 | 203s |  |
| Std/Mod/Interpreter.cp | проверен | 0 / 0 / 0 | 1 | 1s | GUI |
| Std/Mod/Links.cp | проверен | 113 / 17 / 275 | 34 | 654s | GUI |
| Std/Mod/Loader.cp | проверен | 51 / 10 / 14 | 12 | 104s |  |
| Std/Mod/Log.cp | проверен | 35 / 45 / 302 | 0 | 269s | GUI |
| Std/Mod/MenuTool.cp | проверен | 8 / 2 / 7 | 9 | 62s | GUI |
| Std/Mod/Menus.cp | проверен | 40 / 22 / 11 | 65 | 214s | GUI |
| Std/Mod/Pictures.cp | проверен | 377 / 23 / 15 | 2 | 146s | GUI |
| Std/Mod/Rasters.cp | проверен | 321 / 58 / 64 | 8 | 302s | GUI |
| Std/Mod/RastersPng.cp | проверен | 98 / 21 / 2 | 5 | 159s | GUI |
| Std/Mod/Registry.cp | проверен | 8 / 0 / 0 | 0 | 0s |  |
| Std/Mod/Scrollbars.cp | проверен | 217 / 95 / 233 | 9 | 296s | GUI |
| Std/Mod/Scrollers.cp | проверен | 618 / 145 / 234 | 24 | 313s | GUI |
| Std/Mod/Stamps.cp | проверен | 28 / 18 / 192 | 19 | 159s | GUI |
| Std/Mod/StdCFrames.cp | тайм-аут | — |  | > 3600 s | GUI |
| Std/Mod/TabFrames.cp | проверен | 168 / 13 / 959 | 19 | 433s | GUI |
| Std/Mod/TabViews.cp | проверен | 181 / 14 / 3360 | 35 | 463s | GUI |
| Std/Mod/Tables.cp | проверен | 190 / 39 / 625 | 41 | 387s | GUI |
| Std/Mod/TextConv.cp | проверен | 113 / 41 / 198 | 1 | 2953s | GUI |
| Std/Mod/Tiles.cp | проверен | 33 / 25 / 7 | 50 | 275s | GUI |
| Std/Mod/ViewSizer.cp | проверен | 35 / 8 / 8 | 0 | 11s | GUI |
| Std/Mod/Windows.cp | проверен | 100 / 60 / 470 | 96 | 987s | GUI |
| Std/Mod64/Loader.cp | проверен | 51 / 10 / 14 | 12 | 109s |  |
| System/Mod/Console.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| System/Mod/Containers.cp | проверен | 860 / 62 / 298 | 37 | 538s | GUI |
| System/Mod/Controllers.cp | проверен | 81 / 4 / 33 | 14 | 24s | GUI |
| System/Mod/Controls.cp | проверен | 174 / 17 / 50 | 215 | 491s | GUI |
| System/Mod/Converters.cp | проверен | 24 / 3 / 9 | 0 | 12s |  |
| System/Mod/Dates.cp | проверен | 42 / 27 / 0 | 0 | 2s |  |
| System/Mod/Dialog.cp | проверен | 4 / 0 / 0 | 98 | 209s | GUI |
| System/Mod/Documents.cp | проверен | 143 / 87 / 2261 | 62 | 338s | GUI |
| System/Mod/Files.cp | проверен | 4 / 1 / 0 | 0 | 0s |  |
| System/Mod/Files64.cp | проверен | 4 / 1 / 0 | 0 | 0s |  |
| System/Mod/Fonts.cp | проверен | 6 / 1 / 0 | 0 | 0s |  |
| System/Mod/In.cp | проверен | 5 / 1 / 1 | 2 | 1s | GUI |
| System/Mod/Int64.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| System/Mod/Integers.cp | проверен | 35 / 42 / 175 | 33 | 242s |  |
| System/Mod/Kernel.cp | проверен | 172 / 25 / 183 | 90 | 162s |  |
| System/Mod/Librarian.cp | проверен | 5 / 5 / 2 | 2 | 4s |  |
| System/Mod/Log.cp | проверен | 19 / 0 / 0 | 0 | 0s |  |
| System/Mod/Loop.cp | проверен | 3 / 3 / 6 | 0 | 14s |  |
| System/Mod/Math.cp | проверен | 13 / 0 / 2 | 8 | 1s |  |
| System/Mod/Mechanisms.cp | проверен | 0 / 7 / 0 | 1 | 1s | GUI |
| System/Mod/Meta.cp | проверен | 31 / 15 / 23 | 51 | 19s |  |
| System/Mod/Models.cp | проверен | 81 / 32 / 0 | 0 | 22s | GUI |
| System/Mod/Ports.cp | проверен | 163 / 103 / 24 | 0 | 11s | GUI |
| System/Mod/Printers.cp | проверен | 13 / 0 / 0 | 0 | 0s | GUI |
| System/Mod/Printing.cp | проверен | 42 / 19 / 1 | 3 | 32s | GUI |
| System/Mod/Properties.cp | проверен | 51 / 9 / 1 | 6 | 13s | GUI |
| System/Mod/SMath.cp | проверен | 13 / 0 / 2 | 6 | 0s |  |
| System/Mod/Sequencers.cp | проверен | 11 / 1 / 3 | 0 | 0s |  |
| System/Mod/Services.cp | проверен | 972 / 15 / 1577 | 4 | 1650s |  |
| System/Mod/Stores.cp | проверен | 71 / 9 / 150 | 62 | 114s |  |
| System/Mod/Stores64.cp | проверен | 77 / 90 / 12 | 18 | 33s |  |
| System/Mod/Strings.cp | проверен | 215 / 18 / 538 | 9 | 509s |  |
| System/Mod/Utf.cp | проверен | 35 / 1 / 1 | 1 | 2s |  |
| System/Mod/Views.cp | проверен | 241 / 89 / 8 | 56 | 305s | GUI |
| System/Mod/Windows.cp | проверен | 305 / 66 / 549 | 32 | 249s | GUI |
| System/Mod64/Int64.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| System/Mod64/Kernel.cp | проверен | 136 / 29 / 114 | 109 | 155s |  |
| System/Mod64/Kernel64.cp | проверен | 27 / 18 / 4 | 0 | 157s |  |
| System/Mod64/Math.cp | проверен | 15 / 1 / 2 | 8 | 1s |  |
| System/Mod64/Stores64.cp | проверен | 77 / 90 / 12 | 18 | 41s |  |
| System/Mod64Active/Kernel.cp | проверен | 136 / 30 / 191 | 151 | 198s |  |
| System/Mod64Active/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| System/ModActive/Kernel.cp | проверен | 190 / 34 / 148 | 141 | 222s |  |
| System/ModActive/Os.cp | проверен | 7 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Poller.cp | проверен | 4 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Taskarch.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System/ModActive/Tasks.cp | проверен | 48 / 27 / 13 | 123 | 121s | GUI |
| System_dev/Mod/ActionTrap.cp | проверен | 5 / 3 / 6 | 0 | 1s |  |
| System_dev/Mod/Basic.cp | проверен | 29 / 1 / 0 | 0 | 2s |  |
| System_dev/Mod/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod/Clock.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/Co.cp | проверен | 0 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/CoTests.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/GcBench.cp | проверен | 80 / 4 / 36 | 0 | 391s |  |
| System_dev/Mod/GcMany.cp | проверен | 26 / 4 / 9 | 9 | 8s |  |
| System_dev/Mod/GcStack.cp | проверен | 4 / 0 / 3 | 1 | 1s |  |
| System_dev/Mod/GcStacks.cp | проверен | 47 / 1 / 14 | 0 | 4s |  |
| System_dev/Mod/Heap.cp | проверен | 14 / 1 / 2 | 1 | 1s |  |
| System_dev/Mod/Hooks.cp | проверен | 14 / 1 / 4 | 6 | 89s |  |
| System_dev/Mod/InHeap.cp | проверен | 71 / 11 / 13 | 0 | 55s |  |
| System_dev/Mod/Int64.cp | проверен | 0 / 2 / 0 | 5 | 0s |  |
| System_dev/Mod/Later.cp | проверен | 13 / 0 / 19 | 0 | 28s |  |
| System_dev/Mod/LaterBad.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/LaterCode.cp | проверен | 1 / 0 / 1 | 0 | 0s |  |
| System_dev/Mod/LaterHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Main.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Perf.cp | проверен | 10 / 1 / 6 | 0 | 20s |  |
| System_dev/Mod/PinCode.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinFree.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/PinHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Pins.cp | проверен | 104 / 0 / 1 | 0 | 932s |  |
| System_dev/Mod/Pump.cp | проверен | 1 / 1 / 1 | 0 | 0s |  |
| System_dev/Mod/Regs.cp | проверен | 12 / 1 / 0 | 0 | 0s |  |
| System_dev/Mod/Support.cp | проверен | 11 / 4 / 0 | 0 | 1s |  |
| System_dev/Mod/Tasks.cp | проверен | 269 / 31 / 160 | 2 | 92s |  |
| System_dev/Mod/ThreadBench.cp | проверен | 17 / 1 / 16 | 7 | 7s |  |
| System_dev/Mod/ThreadHeap.cp | проверен | 71 / 19 / 83 | 8 | 166s |  |
| System_dev/Mod/Tomb.cp | проверен | 2 / 0 / 3 | 5 | 0s |  |
| System_dev/Mod/TombCode.cp | проверен | 1 / 0 / 0 | 0 | 1s |  |
| System_dev/Mod/TombHold.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/Trap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/TrapStack.cp | проверен | 0 / 2 / 1 | 3 | 0s |  |
| System_dev/Mod/TryTrap.cp | проверен | 0 / 2 / 0 | 2 | 0s |  |
| System_dev/Mod/UnloadGuard.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod/UnloadGuardCode.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| System_dev/Mod/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod/WinPins.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| System_dev/Mod/WorkerThread.cp | проверен | 9 / 7 / 10 | 6 | 8s |  |
| System_dev/Mod64/Bench.cp | проверен | 211 / 20 / 71 | 0 | 23s |  |
| System_dev/Mod64/CRaw.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| System_dev/Mod64/Clock.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| System_dev/Mod64/Co.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| System_dev/Mod64/SchedTrap.cp | проверен | 24 / 6 / 3 | 1 | 5s |  |
| System_dev/Mod64/StackDirs.cp | проверен | 113 / 5 / 41 | 3 | 97s |  |
| System_dev/Mod64/TasksObj.cp | проверен | 2195 / 89 / 206 | 1 | 514s |  |
| System_dev/Mod64/TasksSim.cp | проверен | 215 / 27 / 61 | 44 | 241s | GUI |
| System_dev/Mod64/Unload.cp | проверен | 11 / 3 / 9 | 3 | 92s | GUI |
| System_dev/Mod64/UnloadCode.cp | проверен | 11 / 2 / 0 | 0 | 2s |  |
| System_dev/Mod64Active/ThreadRegBench.cp | проверен | 11 / 0 / 2 | 0 | 1s |  |
| System_dev/Mod64Active/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/Mod64Active/WinTasks.cp | проверен | 94 / 11 / 17 | 0 | 13s |  |
| System_dev/Mod64Active/WinThreadHeap.cp | проверен | 51 / 17 / 68 | 6 | 76s |  |
| System_dev/ModActive/Os.cp | проверен | 40 / 9 / 5 | 9 | 15s |  |
| System_dev/ModActive/VariantProbe.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| System_dev/ModWin/WinPace.cp | проверен | 0 / 0 / 28 | 0 | 36s |  |
| Text/Mod/Cmds.cp | проверен | 41 / 31 / 16 | 62 | 173s | GUI |
| Text/Mod/Controllers.cp | проверен | 212 / 135 / 765 | 32 | 460s | GUI |
| Text/Mod/Mappers.cp | проверен | 148 / 46 / 74 | 17 | 237s | GUI |
| Text/Mod/Models.cp | проверен | 246 / 50 / 241 | 67 | 191s | GUI |
| Text/Mod/Rulers.cp | проверен | 341 / 123 / 448 | 52 | 402s | GUI |
| Text/Mod/Setters.cp | проверен | 388 / 102 / 35 | 19 | 160s | GUI |
| Text/Mod/Views.cp | проверен | 144 / 64 / 121 | 47 | 247s | GUI |
| Unit/Mod/Assert.cp | проверен | 188 / 13 / 93 | 1 | 60s |  |
| Unit/Mod/Runner.cp | проверен | 72 / 39 / 34 | 12 | 169s | GUI |
| Unit_dev/Mod/BadSetup.cp | проверен | 0 / 3 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Cyr.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Example.cp | проверен | 1 / 0 / 0 | 0 | 0s |  |
| Unit_dev/Mod/Main.cp | проверен | 5 / 1 / 0 | 2 | 0s | GUI |
| Unit_dev/Mod/Probe.cp | проверен | 0 / 5 / 0 | 0 | 0s |  |
| Web/Mod/Brotli.cp | проверен | 118 / 39 / 106 | 26 | 440s |  |
| Web/Mod/BrotliDict.cp | проверен | 40 / 20 / 11 | 6 | 103s |  |
| Web/Mod/Deflate.cp | проверен | 207 / 57 / 42 | 27 | 369s |  |
| Web/Mod/Encoding.cp | проверен | 126 / 12 / 17 | 0 | 105s |  |
| Web/Mod/Hpack.cp | проверен | 15 / 20 / 86 | 43 | 165s |  |
| Web/Mod/Http.cp | проверен | 109 / 46 / 92 | 15 | 552s |  |
| Web/Mod/Json.cp | проверен | 59 / 18 / 4 | 4 | 86s |  |
| Web/Mod/Multipart.cp | проверен | 42 / 17 / 39 | 2 | 402s |  |
| Web/Mod/Ws.cp | проверен | 96 / 52 / 11 | 0 | 144s |  |
| Web/Mod/WsDeflate.cp | проверен | 74 / 13 / 13 | 5 | 52s |  |
| Web/Mod/Zstd.cp | проверен | 56 / 38 / 46 | 40 | 314s |  |
| Web/ModActive/Chain.cp | проверен | 272 / 70 / 22 | 14 | 264s |  |
| Web/ModActive/Client.cp | проверен | 123 / 53 / 66 | 11 | 248s |  |
| Web/ModActive/Connect.cp | проверен | 133 / 36 / 78 | 3 | 646s |  |
| Web/ModActive/Elm.cp | проверен | 108 / 39 / 259 | 23 | 279s |  |
| Web/ModActive/Form.cp | проверен | 344 / 109 / 56 | 66 | 471s |  |
| Web/ModActive/H2.cp | проверен | 405 / 65 / 124 | 59 | 518s |  |
| Web/ModActive/H2Client.cp | проверен | 59 / 17 / 50 | 37 | 168s |  |
| Web/ModActive/H3.cp | проверен | 297 / 49 / 36 | 64 | 458s |  |
| Web/ModActive/H3Transport.cp | проверен | 462 / 151 / 420 | 25 | 521s |  |
| Web/ModActive/Qpack.cp | проверен | 178 / 11 / 706 | 12 | 2386s |  |
| Web/ModActive/Quic.cp | проверен | 374 / 68 / 14 | 116 | 130s |  |
| Web/ModActive/QuicCrypto.cp | проверен | 335 / 27 / 69 | 5 | 286s |  |
| Web/ModActive/QuicServer.cp | проверен | 98 / 13 / 8 | 6 | 33s |  |
| Web/ModActive/QuicWire.cp | проверен | 196 / 78 / 12 | 2 | 176s |  |
| Web/ModActive/Reload.cp | проверен | 18 / 3 / 13 | 6 | 181s |  |
| Web/ModActive/Reply.cp | проверен | 435 / 101 / 152 | 36 | 839s |  |
| Web/ModActive/Server.cp | проверен | 286 / 38 / 110 | 117 | 391s |  |
| Web/ModActive/Sse.cp | проверен | 161 / 27 / 118 | 0 | 186s |  |
| Web/ModActive/Static.cp | проверен | 92 / 13 / 30 | 2 | 70s |  |
| Web/ModActive/Tls.cp | проверен | 74 / 70 / 42 | 1 | 822s |  |
| Web/ModActive/Transport.cp | проверен | 139 / 37 / 15 | 3 | 182s |  |
| Web/ModActive/TransportH2.cp | проверен | 130 / 19 / 399 | 21 | 291s |  |
| Web/ModActive/Upload.cp | проверен | 53 / 17 / 19 | 0 | 21s |  |
| Web/ModActive/WsActor.cp | проверен | 121 / 37 / 28 | 0 | 93s |  |
| Web/ModActive/WsClient.cp | проверен | 104 / 28 / 302 | 5 | 352s |  |
| Web/ModActive/WsServer.cp | проверен | 312 / 38 / 45 | 3 | 203s |  |
| Web_dev/Mod/Bench.cp | проверен | 16 / 5 / 66 | 0 | 23s |  |
| Web_dev/Mod/BenchChain.cp | проверен | 32 / 7 / 9 | 0 | 11s |  |
| Web_dev/Mod/Brotli.cp | проверен | 19 / 3 / 46 | 7 | 437s |  |
| Web_dev/Mod/BrotliData.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/Chain.cp | проверен | 105 / 20 / 427 | 25 | 217s |  |
| Web_dev/Mod/Client.cp | проверен | 32 / 8 / 94 | 2 | 105s |  |
| Web_dev/Mod/Compress.cp | проверен | 81 / 31 / 174 | 27 | 239s |  |
| Web_dev/Mod/CompressServe.cp | проверен | 65 / 16 / 138 | 5 | 195s |  |
| Web_dev/Mod/Config.cp | проверен | 46 / 4 / 117 | 1 | 111s |  |
| Web_dev/Mod/Connect.cp | проверен | 20 / 16 / 14 | 41 | 197s |  |
| Web_dev/Mod/Deflate.cp | проверен | 178 / 17 / 250 | 8 | 691s |  |
| Web_dev/Mod/DeflateData.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod/Early.cp | проверен | 15 / 5 / 11 | 6 | 48s |  |
| Web_dev/Mod/Elm.cp | проверен | 154 / 20 / 13 | 49 | 240s |  |
| Web_dev/Mod/Form.cp | проверен | 281 / 8 / 125 | 6 | 467s |  |
| Web_dev/Mod/H2.cp | проверен | 48 / 22 / 13 | 35 | 93s |  |
| Web_dev/Mod/H2Cli.cp | проверен | 88 / 18 / 231 | 6 | 375s |  |
| Web_dev/Mod/H2Client.cp | проверен | 106 / 29 / 240 | 14 | 250s |  |
| Web_dev/Mod/H2Compress.cp | проверен | 55 / 17 / 93 | 3 | 444s |  |
| Web_dev/Mod/H2Serve.cp | проверен | 62 / 15 / 29 | 3 | 28s |  |
| Web_dev/Mod/H2Tail.cp | проверен | 134 / 35 / 93 | 58 | 174s |  |
| Web_dev/Mod/H2Tls.cp | проверен | 61 / 13 / 180 | 3 | 943s |  |
| Web_dev/Mod/H2Up.cp | проверен | 97 / 43 / 26 | 32 | 93s |  |
| Web_dev/Mod/H3.cp | проверен | 71 / 24 / 125 | 44 | 342s |  |
| Web_dev/Mod/H3Alt.cp | проверен | 44 / 5 / 123 | 0 | 465s |  |
| Web_dev/Mod/H3Serve.cp | проверен | 92 / 16 / 106 | 7 | 321s |  |
| Web_dev/Mod/H3Transport.cp | проверен | 89 / 64 / 189 | 44 | 317s |  |
| Web_dev/Mod/Hpack.cp | проверен | 116 / 2 / 7 | 10 | 185s |  |
| Web_dev/Mod/Http.cp | проверен | 40 / 4 / 44 | 14 | 54s |  |
| Web_dev/Mod/Json.cp | проверен | 164 / 47 / 62 | 2 | 133s |  |
| Web_dev/Mod/JsonPkg.cp | проверен | 72 / 4 / 18 | 2 | 9s |  |
| Web_dev/Mod/Multipart.cp | проверен | 75 / 21 / 53 | 16 | 108s |  |
| Web_dev/Mod/Qpack.cp | проверен | 360 / 14 / 127 | 1 | 810s |  |
| Web_dev/Mod/Quic.cp | проверен | 62 / 40 / 236 | 124 | 492s |  |
| Web_dev/Mod/QuicCrypto.cp | проверен | 165 / 11 / 11 | 6 | 125s |  |
| Web_dev/Mod/QuicData.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/QuicServer.cp | проверен | 46 / 8 / 124 | 11 | 311s |  |
| Web_dev/Mod/QuicWire.cp | проверен | 5 / 2 / 10 | 1 | 33s |  |
| Web_dev/Mod/Reload.cp | проверен | 57 / 10 / 52 | 33 | 371s |  |
| Web_dev/Mod/ReloadApp.cp | проверен | 14 / 3 / 1 | 0 | 2s |  |
| Web_dev/Mod/ReloadAppB.cp | проверен | 14 / 3 / 1 | 0 | 2s |  |
| Web_dev/Mod/ReloadBox.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadChain.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Web_dev/Mod/ReloadHalf.cp | проверен | 0 / 1 / 4 | 0 | 0s |  |
| Web_dev/Mod/ReloadLib.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadLibB.cp | проверен | 0 / 1 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadMulti.cp | проверен | 20 / 2 / 0 | 0 | 3s |  |
| Web_dev/Mod/ReloadMultiB.cp | проверен | 20 / 2 / 0 | 0 | 2s |  |
| Web_dev/Mod/ReloadNoClose.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Web_dev/Mod/ReloadRb.cp | проверен | 11 / 3 / 1 | 0 | 2s |  |
| Web_dev/Mod/ReloadRbB.cp | проверен | 11 / 3 / 1 | 0 | 2s |  |
| Web_dev/Mod/ReloadSrc.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/ReloadUse.cp | проверен | 0 / 0 / 3 | 0 | 0s |  |
| Web_dev/Mod/ReloadWsl.cp | проверен | 0 / 1 / 2 | 0 | 0s |  |
| Web_dev/Mod/Reply.cp | проверен | 45 / 8 / 26 | 9 | 71s |  |
| Web_dev/Mod/Server.cp | проверен | 63 / 31 / 32 | 35 | 180s |  |
| Web_dev/Mod/Sse.cp | проверен | 17 / 9 / 18 | 7 | 74s |  |
| Web_dev/Mod/TlsTickets.cp | проверен | 86 / 18 / 143 | 8 | 1773s |  |
| Web_dev/Mod/Transport.cp | проверен | 47 / 0 / 13 | 2 | 44s |  |
| Web_dev/Mod/TransportH2.cp | проверен | 26 / 21 / 60 | 41 | 240s |  |
| Web_dev/Mod/Upload.cp | проверен | 109 / 42 / 46 | 22 | 300s |  |
| Web_dev/Mod/Ws.cp | проверен | 14 / 0 / 4 | 0 | 1s |  |
| Web_dev/Mod/WsActor.cp | проверен | 168 / 16 / 164 | 10 | 345s |  |
| Web_dev/Mod/WsClient.cp | проверен | 84 / 12 / 118 | 1 | 412s |  |
| Web_dev/Mod/WsDeflate.cp | проверен | 114 / 27 / 370 | 22 | 285s |  |
| Web_dev/Mod/WsDeflateCli.cp | проверен | 14 / 2 / 62 | 0 | 349s |  |
| Web_dev/Mod/WsEcho.cp | проверен | 12 / 8 / 107 | 0 | 35s |  |
| Web_dev/Mod/WsServer.cp | проверен | 13 / 17 / 44 | 13 | 85s |  |
| Web_dev/Mod/WsTls.cp | проверен | 49 / 10 / 136 | 3 | 443s |  |
| Web_dev/Mod/WtServe.cp | проверен | 118 / 26 / 128 | 0 | 655s |  |
| Web_dev/Mod/WtUnload.cp | проверен | 20 / 0 / 7 | 0 | 2s |  |
| Web_dev/Mod/WtUnloadBox.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
| Web_dev/Mod/WtUnloadH2.cp | проверен | 0 / 0 / 4 | 0 | 0s |  |
| Web_dev/Mod/WtUnloadH3.cp | проверен | 0 / 0 / 2 | 0 | 0s |  |
| Web_dev/Mod/Zstd.cp | проверен | 23 / 6 / 2 | 15 | 194s |  |
| Web_dev/Mod/ZstdData.cp | проверен | 0 / 0 / 0 | 1 | 0s |  |
| Web_dev/Mod64/Scale.cp | проверен | 48 / 16 / 20 | 2 | 188s |  |
| Win/Mod/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Backends.cp | проверен | 34 / 9 / 82 | 5 | 755s | GUI |
| Win/Mod/Bitmaps.cp | проверен | 348 / 25 / 77 | 8 | 570s | GUI |
| Win/Mod/CFrames.cp | проверен | 12 / 31 / 74 | 211 | 252s | GUI |
| Win/Mod/Clipboard.cp | проверен | 2 / 4 / 10 | 0 | 37s | GUI |
| Win/Mod/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Cmds.cp | проверен | 1 / 0 / 2 | 1 | 13s | GUI |
| Win/Mod/Config.cp | проверен | 0 / 0 / 0 | 0 | 3s |  |
| Win/Mod/Console.cp | проверен | 0 / 0 / 0 | 5 | 10s |  |
| Win/Mod/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Dates.cp | проверен | 14 / 6 / 8 | 0 | 19s |  |
| Win/Mod/Dialog.cp | проверен | 11 / 6 / 21 | 26 | 194s | GUI |
| Win/Mod/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Env.cp | проверен | 14 / 5 / 2 | 1 | 19s |  |
| Win/Mod/Files.cp | проверен | 117 / 15 / 162 | 49 | 171s |  |
| Win/Mod/Files64.cp | проверен | 113 / 18 / 34 | 47 | 184s |  |
| Win/Mod/Fonts.cp | проверен | 60 / 11 / 188 | 10 | 284s | GUI |
| Win/Mod/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Gui.cp | проверен | 0 / 0 / 0 | 1 | 8s |  |
| Win/Mod/Init.cp | проверен | 0 / 2 / 4 | 2 | 102s | GUI |
| Win/Mod/IntDialog.cp | проверен | 2 / 0 / 9 | 1 | 25s |  |
| Win/Mod/IntInit.cp | проверен | 12 / 0 / 0 | 0 | 27s | GUI |
| Win/Mod/IntLoader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/Kernel.cp | проверен | 3 / 5 / 13 | 17 | 24s |  |
| Win/Mod/Loader.cp | проверен | 0 / 0 / 0 | 2 | 0s |  |
| Win/Mod/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Mechanisms.cp | проверен | 16 / 29 / 14 | 26 | 246s | GUI |
| Win/Mod/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/PackedFiles.cp | проверен | 89 / 51 / 1 | 17 | 107s |  |
| Win/Mod/Pictures.cp | проверен | 109 / 19 / 21 | 9 | 330s | GUI |
| Win/Mod/Ports.cp | проверен | 135 / 12 / 188 | 21 | 322s | GUI |
| Win/Mod/Printers.cp | проверен | 36 / 6 / 247 | 1 | 268s | GUI |
| Win/Mod/Rasters.cp | проверен | 100 / 9 / 20 | 2 | 67s | GUI |
| Win/Mod/Registry.cp | проверен | 27 / 1 / 21 | 8 | 122s |  |
| Win/Mod/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 11s | GUI |
| Win/Mod/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod/SqlOdbc.cp | проверен | 34 / 5 / 4 | 22 | 97s |  |
| Win/Mod/SqlOdbc3.cp | проверен | 34 / 5 / 4 | 22 | 116s |  |
| Win/Mod/TabFrames.cp | проверен | 90 / 26 / 89 | 7 | 350s | GUI |
| Win/Mod/TextConv.cp | проверен | 9 / 34 / 0 | 13 | 144s | GUI |
| Win/Mod/Windows.cp | проверен | 27 / 9 / 15 | 61 | 342s | GUI |
| Win/Mod64/Api.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Backends.cp | проверен | 50 / 11 / 93 | 4 | 1061s | GUI |
| Win/Mod64/Bitmaps.cp | проверен | 342 / 25 / 122 | 6 | 624s | GUI |
| Win/Mod64/CFrames.cp | проверен | 12 / 32 / 77 | 211 | 221s | GUI |
| Win/Mod64/Clipboard.cp | проверен | 48 / 3 / 10 | 13 | 221s | GUI |
| Win/Mod64/Cmc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Cmds.cp | проверен | 1 / 0 / 2 | 1 | 7s | GUI |
| Win/Mod64/Config.cp | проверен | 0 / 0 / 0 | 0 | 1s |  |
| Win/Mod64/Console.cp | проверен | 0 / 0 / 0 | 5 | 9s |  |
| Win/Mod64/Ctl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Dates.cp | проверен | 14 / 6 / 8 | 0 | 20s |  |
| Win/Mod64/Dialog.cp | проверен | 7 / 8 / 5 | 11 | 215s | GUI |
| Win/Mod64/Dlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Env.cp | проверен | 14 / 5 / 2 | 1 | 17s |  |
| Win/Mod64/Files.cp | проверен | 162 / 19 / 136 | 22 | 223s |  |
| Win/Mod64/Files64.cp | проверен | 133 / 15 / 59 | 28 | 213s |  |
| Win/Mod64/Fonts.cp | проверен | 60 / 11 / 188 | 10 | 287s | GUI |
| Win/Mod64/GL.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLAux.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/GLUtil.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gdip.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Gui.cp | проверен | 0 / 0 / 0 | 0 | 7s |  |
| Win/Mod64/Init.cp | проверен | 0 / 2 / 5 | 2 | 166s | GUI |
| Win/Mod64/Kernel.cp | проверен | 21 / 1 / 31 | 29 | 130s |  |
| Win/Mod64/Loader.cp | проверен | 0 / 0 / 0 | 1 | 1s |  |
| Win/Mod64/MM.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Mechanisms.cp | проверен | 16 / 29 / 14 | 54 | 221s | GUI |
| Win/Mod64/Net.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ntdll.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Ole.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleAut.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleCtl.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/OleDlg.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/Pace.cp | проверен | 1 / 1 / 0 | 3 | 9s |  |
| Win/Mod64/PackedFiles.cp | проверен | 89 / 51 / 1 | 17 | 117s |  |
| Win/Mod64/Pictures.cp | проверен | 132 / 15 / 19 | 9 | 415s | GUI |
| Win/Mod64/Ports.cp | проверен | 178 / 10 / 167 | 18 | 501s | GUI |
| Win/Mod64/Printers.cp | проверен | 22 / 0 / 268 | 1 | 294s | GUI |
| Win/Mod64/Rasters.cp | проверен | 100 / 9 / 20 | 2 | 61s | GUI |
| Win/Mod64/Registry.cp | проверен | 29 / 1 / 19 | 8 | 114s |  |
| Win/Mod64/Rpc.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/ShowHook.cp | проверен | 0 / 0 / 0 | 0 | 3s | GUI |
| Win/Mod64/Sql.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64/SqlOdbc.cp | проверен | 34 / 5 / 4 | 22 | 97s |  |
| Win/Mod64/SqlOdbc3.cp | проверен | 34 / 5 / 4 | 22 | 128s |  |
| Win/Mod64/TabFrames.cp | проверен | 95 / 26 / 56 | 9 | 404s | GUI |
| Win/Mod64/TextConv.cp | проверен | 13 / 33 / 0 | 11 | 161s | GUI |
| Win/Mod64/Trace.cp | проверен | 90 / 1 / 11 | 0 | 297s |  |
| Win/Mod64/Windows.cp | проверен | 28 / 8 / 15 | 61 | 419s | GUI |
| Win/Mod64Active/AsyncWork.cp | проверен | 65 / 7 / 18 | 6 | 78s |  |
| Win/Mod64Active/BCrypt.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Console.cp | проверен | 19 / 10 / 0 | 7 | 23s |  |
| Win/Mod64Active/Kernel.cp | проверен | 27 / 5 / 35 | 30 | 150s |  |
| Win/Mod64Active/Native.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Win/Mod64Active/Os.cp | проверен | 65 / 12 / 36 | 2 | 94s |  |
| Win/Mod64Active/Sock.cp | заблокирован | интерфейс внешней библиотеки (`MODULE M ["lib"]`): кода нет |  |  |  |
| Xhtml/Mod/EntitySets.cp | проверен | 1 / 6 / 0 | 0 | 0s |  |
| Xhtml/Mod/Exporter.cp | проверен | 46 / 40 / 7 | 12 | 69s | GUI |
| Xhtml/Mod/StdFileWriters.cp | проверен | 84 / 36 / 79 | 6 | 224s |  |
| Xhtml/Mod/TextTableMarkers.cp | проверен | 74 / 11 / 0 | 0 | 7s | GUI |
| Xhtml/Mod/Writers.cp | проверен | 0 / 0 / 0 | 0 | 0s |  |
