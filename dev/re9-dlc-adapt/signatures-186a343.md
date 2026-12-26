| Line | Function | Pattern | Tokens | Wildcard positions | Note |
|---|---|---|---|---|---|
| 58 | on_initialize | `48 ? ? 18 00 41 ? ? ? 88 0D ? ? ? ?` | 15 | 1,2,6,7,8,11,12,13,14 |  |
| 59 | on_initialize | `48 ? ? 18 00 0F ? ? 88 0D ? ? ? ? 49 ? ? ? 48` | 19 | 1,2,6,7,10,11,12,13,15,16,17 |  |
| 80 | on_initialize | `29 c8 0f 87 ? ? ? ? 8b 84` | 10 | 4,5,6,7 |  |
| 89 | on_initialize | `29 c8 0f 87 ? ? ? ? 31 C0 2B` | 11 | 4,5,6,7 |  |
| 98 | on_initialize | `8b 84 ? ? ? ? ? 29 c8 0f 87 ? ? ? ?` | 15 | 2,3,4,5,6,11,12,13,14 |  |
| 434 | immediate_patch_re8 | `E8 ? ? ? ? 3D F2 01 00 00 0F 84 ? ? ? ? 48 8D 0D ? ? ? ? E8` | 24 | 1,2,3,4,12,13,14,15,19,20,21,22 |  |
| 453 | immediate_patch_re8 | `8D ? 02 E8 ? ? ? ? 0F B6 C8 48 ? ? 50 48 ? ? 18 0F` | 20 | 1,4,5,6,7,12,13,16,17 |  |
| 460 | immediate_patch_re8 | `8D ? 05 E8 ? ? ? ? 0F B6 C8 48 ? ? 50 48 ? ? 18 0F` | 20 | 1,4,5,6,7,12,13,16,17 |  |
| 471 | immediate_patch_re8 | `72 ? 41 8B ? E8 ? ? ? ? 0F B6 C8 48 ? ? 50 48 ? ? 18 0F` | 22 | 1,4,6,7,8,9,14,15,18,19 |  |
| 494 | immediate_patch_re4 | `48 8B 8D D0 03 00 00 48 29 C1 75 ?` | 12 | 11 |  |
| 501 | immediate_patch_re4 | `88 85 92 01 00 00` | 6 | - |  |
| 511 | immediate_patch_re4 | `75 ? 50 F7 D0` | 5 | 1 |  |
| 1166 | restore_unencrypted_paks | `C5 F8 57 C0 C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? C5 FC 11 44 24 ? 48` | 47 | 9,10,11,12,18,19,20,21,27,28,29,30,36,37,38,39,45 |  |
| 1167 | restore_unencrypted_paks | `C5 F8 57 C0 C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? 48 C1 ? 10` | 53 | 9,10,11,12,18,19,20,21,27,28,29,30,36,37,38,39,45,46,47,48,51 | MHWILDS v1.041 |
| 1168 | restore_unencrypted_paks | `C5 F8 57 C0 C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? C5 FC 11 84 24 ? ? ? ? 48 8B ? ? 00 00 00 48 C1 ? 10` | 60 | 9,10,11,12,18,19,20,21,27,28,29,30,36,37,38,39,45,46,47,48,51,52,58 | MHSTORIES3 |
| 1169 | restore_unencrypted_paks | `48 8B 05 ? ? ? ? 49 33 ? C0 00 00 00 C5 F1 EF C9 C5 F9 EF C0 C5 FC 11 45 ? C5 FC 11 4D ? C5 FC 11 4D ? C5 FC 11 4D ? C5 FC 11 4D ? 48 A9 00 00 F8 FF` | 53 | 3,4,5,6,9,26,31,36,41,46 | PRAGMATA |
| 1170 | restore_unencrypted_paks | `C5 F8 57 C0 C5 FC 11 45 ? C5 FC 11 45 ? C5 FC 11 45 ? C5 FC 11 45 ? C5 FC 11 45 ? 48 C1 E9 10` | 33 | 8,13,18,23,28 | RE9 v1.0.0.0 |
| 1189 | restore_unencrypted_paks | `48 8B 8E C0 00 00 00 48 C1 E9 ?` | 11 | 10 |  |
| 1190 | restore_unencrypted_paks | `48 8B ? C0 00 00 00 48 C1 ? 10 4C 21 ? 48 8B 0D ? ? ? ? 48 C1 ? 10 4C 21 ? 48 39 ? 75 ? 48 83 ? 30 FF 74 ? 31 ? 4C 89 ? 31 ? 45 31 ? C5 F8 77` | 53 | 2,9,13,17,18,19,20,23,27,30,32,35,39,41,44,46,49 | MHSTORIES3, hope its the last thing that is like this |
| 1191 | restore_unencrypted_paks | `48 8B 05 ? ? ? ? 49 33 86 C0 00 00 00 48 A9 00 00 F8 FF 75 ? 49 83 7E 30 FF 74 ? 49 8D 4E 30 45 33 C0 33 D2 C5 F8 77` | 41 | 3,4,5,6,21,28 | PRAGMATA |
| 1192 | restore_unencrypted_paks | `E9 ? ? ? ? 8B 8E 70 01 00 00 48 85 C9 74 ? 48 8B 86 68 01 00 00 48 C1 E1 04` | 27 | 1,2,3,4,15 | DD2 dark arisen |
| 1423 | immediate_patch_dd2 | `39 0C 82 74 ?` | 5 | 4 |  |
| 1447 | immediate_patch_dd2 | `48 8D 0D ? ? ? ?` | 7 | 3,4,5,6 |  |
| 1472 | immediate_patch_dd2 | `81 ? E1 53 BD 4C` | 6 | 1 |  |
| 1474 | immediate_patch_dd2 | `81 ? E1 53 BD 4C` | 6 | 1 |  |
| 1485 | immediate_patch_dd2 | `41 8B ? ? 78 83 ? 07 ? ? 75 ?` | 12 | 2,3,6,8,9,11 |  |
| 1521 | immediate_patch_dd2 | `49 3B D0 75 ? ? 8B ? ? ? ? ? ? 8B ? ? ? ? ? ? 8B ? ? 8B ? ? ? ? ?` | 29 | 4,5,7,8,9,10,11,12,14,15,16,17,18,19,21,22,24,25,26,27,28 |  |
| 1535 | immediate_patch_dd2 | `00 00 2F 00 6E 00 61 00 74 00 69 00 76 00 65 00 73 00 2F 00 00 00` | 22 | - |  |
| 1743 | immediate_patch_re9 | `E1 53 BD 4C 75 ?` | 6 | 5 |  |
| 1745 | immediate_patch_re9 | `E1 53 BD 4C 75 ?` | 6 | 5 |  |
| 1757 | immediate_patch_re9 | `48 89 74 08 08 48 89 F0` | 8 | - | commented out |
| 1763 | immediate_patch_re9 | `48 31 E1 E8 ? ? ? ? *[5] C5 F8 28 B4 24 D0 01 00 00 *[5] 48 81 C4 E8 01 00 00` | 26 | 4,5,6,7,8,18 |  |
| 1868 | immediate_patch_re9 | `48 89 ? 08 08` | 5 | 2 |  |
| 1870 | immediate_patch_re9 | `48 89 ? 08 08` | 5 | 2 |  |
| 1977 | immediate_patch_re9 | `41 B9 FF FF FF FF E8 ? ? ? ? 48 89 BE` | 14 | 7,8,9,10 |  |
| 1991 | immediate_patch_re9 | `? 8b ? 08 ? 8b ? 10 ? 8b ? 18 48 85 c9 0f 84 ? ? ? ? ff d0` | 23 | 0,2,4,6,8,10,17,18,19,20 | observed in RE9 PC, MHSTORIES 3 |
| 1992 | immediate_patch_re9 | `? 8b ? 08 ? 8b ? 10 ? 8b ? 18 48 85 c9 74 ? ff d0` | 19 | 0,2,4,6,8,10,16 | Rare path sometimes taken. seen in both. |
| 2072 | immediate_patch_re9 | `4C 89 ? 24 40 00 00 00 41 ?` | 10 | 2,9 |  |
| 2141 | immediate_patch_re9 | `4C 89 ? 24 40 00 00 00 41 ?` | 10 | 2,9 |  |
| 2347 | remove_stack_destroyer | `48 89 11 48 c7 04 24 00 00 00 00 48 81 c4 28 01 00 00` | 18 | - |  |
| 2830 | find_try_hook_via_file_load_win32_create_file | `48 8D 56 08 48 8D 7C 24 ? 48 C7 07 00 00 00 00 48 8B 0D ? ? ? ? 48 8B 01 4C 8D 05 ? ? ? ? 49 89 F9 FF 50 20 48 8B 0F 85 C0` | 44 | 8,19,20,21,22,29,30,31,32 | MHWILDS v1041/MHSTORIES3 |
| 2831 | find_try_hook_via_file_load_win32_create_file | `48 8D 56 08 48 8B 01 4C 8D 4D ? 4C 8D 05 ? ? ? ? FF 50 20 85 C0` | 23 | 10,14,15,16,17 | Pragmata |
