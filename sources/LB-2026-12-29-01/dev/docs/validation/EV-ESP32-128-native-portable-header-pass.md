# EV-ESP32-128 — Owner-run expanded native header qualification PASS

Date 2026-12-17. Tested exact Luma commit `c81a91d9251ed3d557e7f0919f0017b7b60b0600`, tree `306107ace0056d02ed54000731430c65510bdd91`; SDK v6.1.1 commit `051e4c4eb20346e043cdd47bc388fde75ff8af63`, tree `798452144f9675ca32cd3700eac2f0b961da279a`. Both commit/tree pairs independently checked in GitHub. Original owner log `Luma-EV-ESP32-128-oGt3wf.log`: 105,887 bytes, 960 lines, SHA256 `ef4ef3f0cdc09db58fa18beb52076244a8b1f7e93654b38ed5a358011d3764cf` independently calculated from local original (Library text windows also corroborate; no raw-byte comparison against Library rendering). No firmware binary, personal paths or raw log uploaded to Git.

## Executed groups

| Step | Actual owner WSL outcome |
|---|---|
| Expanded static qualification header manifest | 11 modules, 60 public + 29 app-private, **PASS**; 8/8 exact negative fixtures |
| Full output structural audit tests | **18/18 PASS**, 3.235s |
| Exact checker mutation suite | **14/14 PASS** |
| Native configure, generate | 19.9s/0.6s, PASS; all 11 declared module names in actual IDF component list |
| Xtensa GCC/G++ 15.2.0 two existing first-party qualification TUs | PASS, [501/512] qualification_core.cpp, [502/512] qualification_main.cpp |
| Native ELF link, unsigned app/bootloader generation | PASS; link [506/512], project 512/512, nested bootloader 143/143 |
| Canonical structural output audit | **PASS**, persisted receipt, runner_exit=0 |

Expanded entry directly includes the explicit inventory probe and clean source checkout is pinned. This provides actual compile evidence for the header parse coverage (not an independent compiler dependency-trace audit); no proof of full template instantiation, library usage/link closure, runtime, timing or hardware operation. Qualification output is deliberately non-product. App remains 121,200 bytes; bootloader 25,904 bytes. Equal image sizes to EV127 do not imply equal artifact bytes. The regenerated app and bootloader hashes differ; byte equivalence between ELF and BIN is not attested.

## Cross-checks and receipt values

Agent and delegated independent review matched 3/3 input SHA256s from staged/exact source bytes and current Git blob identities:
- `firmware/main/qualification_core.cpp`: `f3b123c495452a93a61457b80fc9a590f2a7a19d783a12247c77285b0050d728`
- `firmware/main/qualification_main.cpp`: `c77e48bd6c00c5451dc1ca94171997f0598a333925c138487c5434a5e97f8a7b`
- `docs/research/DUAL_PARTITIONS_CANDIDATE.csv`: `b44ebe25f7c18de8069fba5c771fca6ebe65179cc952daad167142b192038be5`

Probe header SHA256 `89e2230941a9053770cc2865b8d2770a940812559208cd96595d915d43040e81` from locally staged content, Git blob `d679cb243deabde37b2a77774eb7c82bf8fc6392`. Compiler executable receipt hash `f556eb8b42ff8c0bb748243afa391a216b3482b7d3724e5c2aa6870952b76b74`; not package-wide lock or package authenticity. Link plan SHA256 `ad84d2151fbc7cbdbd89da074ba21e320fe8d3fcc06414f9af55aa49ee1575a4`, link execution attestation false. SDK checkout reports 28 recursive submodule statuses; official tree matches EV127. Image resolved min/max silicon revisions 300–399 covers declared DEV-01 301 and DEV-02 300. Image chip=0, target esp32, seven partitions, 1,835,008 B OTA slot and end 4,128,768 B; bootloader offset 0x1000, partition offset 0xe000, application offset 0x20000. Unsigned candidate headroom 1,438,556 B; bootloader headroom 27,344 B. Signed/padded image gate, actual reference board qualification and product qualification explicitly NOT RUN; flash_authorized=false.

Output SHA256 from actual receipt (11):
- `bootloader/bootloader.bin`: `8c12ea980cdfe66f7e73ed2d3d255a5bf757a3b6b67b042d27bf438b575652fa`
- `compile_commands.json`: `17256d746f42da9d6559138b7e9c9f5fa0b753fd3109d83679595049c72eae87`
- `flasher_args.json`: `e2aa43ea4644a14032aadcc55975c85bcadef57d0dd53601bedd9ec0e1b3a96d`
- `luma_qualification_not_product.bin`: `a59330d74714112a75c280d6ee2b5e97db9b14058bdd6c3c136e3bbc7baa7636`
- `luma_qualification_not_product.elf`: `4c2493055b09cf3a4bf921b813b3a1c84c84602c658a69225e79fbcef0e57b43`
- `luma_qualification_not_product.map`: `4ff54b06856094075dd95062c3ac6780996b6a000702e677a308296877407923`
- `ota_data_initial.bin`: `7d2c7ac4888bfd75cd5f56e8d61f69595121183afc81556c876732fd3782c62f`
- `partition_table/partition-table.bin`: `56b98f322ec59721381a4835cfa5b3fee6cbd8a4569137aa7bb1c2e374b207bc`
- `sdkconfig`: `e50abbcb291b121fe26f3fa15937b8a8773e1e86073f6cc86be93bcfef3c4ea1`
- `toolchain/cxxflags`: `17e7ed3dcf54d94aedbdc19884eb529cf3fbc7a09e54b82ef141dde339e0292c`
- `toolchain/ldflags`: `0882bd89337f1e7949a99b6d96b1fff733639561359a71d6f0507168ac7c42dc`

## Remaining scope and next increment

EV127 and EV128 static candidate evidence preserved, actual native PASS now supersedes EV128 native NOT RUN only for this exact owner-executed source and SDK. B02 native expanded header parse obstacle resolved; package archive/installed-tool lock, C ABI, full product composition and actual target include/link proof remain open. B09 actual target Architecture Guard and CI remain open. Next safe development: concrete inert portable composition template instantiation, candidate package archive/installed provenance audit, and native compiler include/dependency checks. No physical operation, no gate/task DONE or product/release/merge authorization. 83 previously unrun unrelated host mutation registrations and current Clang qualification remain separate.
