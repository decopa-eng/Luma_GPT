# EV-ESP32-127 — First real ESP32 native structural output audit PASS

Date 2026-12-17. Evidence class **owner-executed native qualification build plus structural output audit PASS; agent verified local log, source inputs and upstream Git object identities**. Tested Luma commit `fbe3196d6c6fdaf687ed418c3a53bc650fa9b7e2`, tree `6b92ebf2d7b17ee9fde7f0312a77f6c6f6f5c2ee`; SDK v6.1.1 commit `051e4c4eb20346e043cdd47bc388fde75ff8af63`, tree `798452144f9675ca32cd3700eac2f0b961da279a`. Both commit/tree pairs independently read from GitHub and equal the runner receipt. No production composition, physical/flash/release permission or gate promotion.

## Actual owner execution

Input `Luma-EV-ESP32-127-dio1as.log`, 106,323 bytes, 965 lines, SHA256 `318135d78127e0fbc13022dcca4388bf58a0205d28a78409aaa94bafd218407c` computed from original same-name Downloads file; Library first/last windows separately read and corroborate. Receipt parsed from original log. No byte-equivalence claim to Library rendering, no binary or raw personal paths committed. Owner ran fresh out-of-source canonical qualification with exact source/SDK check and active Xtensa compile tool. Reported SDK checkout preflight 28 recursive submodule status records (all clean status prefix, not independent full archive/vendor binary authenticity attestation). GCC/G++ GNU 15.2.0, Python 3.14.4, Git 2.53.0.

| Group | Actual outcome |
|---|---|
| Updated entire output audit unittest suite | **18/18 PASS**, 2.505s (including actual checkout, real host Ninja link shape, missing/symlink escape and all three response file tests) |
| Updated exact checker omission mutations | **14/14 PASS** (old 10 and all four added response-file cases) |
| Native CMake configure/generate | PASS 17.1s/0.7s; bootloader 13.3s/0.2s |
| Two first-party native C++ translation units, actual Xtensa compiler | PASS; [501/512], [502/512], verified effective C++20, -Os, no exceptions/RTTI and marker by final auditor |
| ELF link / app and bootloader generation | PASS; main build 512 steps, nested bootloader 143 steps; app 121,200 B and bootloader 25,904 B |
| Canonical structural output audit | **PASS, runner_exit=0**, persisted receipt reported, exact SDK response-file hashes in receipt; previously rejecting EV-ESP32-126 remains retained as FAIL |

The owner Linux run supersedes the local managed-Windows symlink privilege ERROR and previous test selections for this exact tested checker, without rewriting those historical results. Managed-agent WSL access still not established.

## Receipt values (observed, not independent binary inspection)

Target esp32, image chip ID 0, resolved config/image revision interval **300–399**. Covers declared DEV-01=301 and DEV-02=300; **coverage only**, not actual reference board admission, GPIO/JEDEC/power/eFuse/backup validation or device HIL. Seven valid candidate partition rows, end 4,128,768 B, OTA slots 1,835,008 B; bootloader offset 0x1000, partition offset 0xe000, application offset 0x20000. App unsigned necessary size gate headroom 1,438,556 B (signed/padded gate NOT RUN); SDK reports 93% slot slack, bootloader 27,344 B headroom (51%). The 121,200 B app is deliberately non-product. Link plan hash `9544a96baa5cdaaa89dd877afa743a5a798dee3da4ac172ad30b88e2161ae259`; link execution attestation false; C3 ECO7 link plan NA. Compiler executable hash `f556eb8b42ff8c0bb748243afa391a216b3482b7d3724e5c2aa6870952b76b74` (not installed package lock).

Independent check from exact EV-HOST-123 source ZIP: both first-party TUs and the pinned CSV bytes match all three reported SHA256 inputs and current Git blob identities, 3/3 PASS:

| Source input | Git blob | SHA256 |
|---|---|---|
| firmware/main/qualification_core.cpp | 83cda4c4d218488548a81d5769a1b656926a469e | f3b123c495452a93a61457b80fc9a590f2a7a19d783a12247c77285b0050d728 |
| firmware/main/qualification_main.cpp | bb220db3a11b85c81e2fe9f7eaa705ecac2af5d5 | 2d5fe543fbc798a7d426c11dac1c97f4883b7200fe811eb5d3d58009ef7f4f53 |
| docs/research/DUAL_PARTITIONS_CANDIDATE.csv | 2a15ed10c117b8bb3121b773546e9279099cd5e2 | b44ebe25f7c18de8069fba5c771fca6ebe65179cc952daad167142b192038be5 |

### Reported output SHA256 ledger (11 records)

- `bootloader/bootloader.bin`: `82db4d6a172506ead63475c2c7b66739a832f47dd9bfcdc7f6ce852cf57f1a13`
- `compile_commands.json`: `84000db814800c3c9b101f3b77a2fca1f31a4659f43664e09ee8a0a693a0e4f1`
- `flasher_args.json`: `e2aa43ea4644a14032aadcc55975c85bcadef57d0dd53601bedd9ec0e1b3a96d`
- `luma_qualification_not_product.bin`: `57274bdbbeb8cb4f1726c4683049175b63b4b93ab3fdda35979ef515b0657498`
- `luma_qualification_not_product.elf`: `7fa7e8348b6ed102d0037a1831e33a1b0dc5f467554f3eaf5f4f7bba50e2923b`
- `luma_qualification_not_product.map`: `e71b0c39e4bba7909fcdb6089d8c21d126874cc6964143062738c73c6fd49e40`
- `ota_data_initial.bin`: `7d2c7ac4888bfd75cd5f56e8d61f69595121183afc81556c876732fd3782c62f`
- `partition_table/partition-table.bin`: `56b98f322ec59721381a4835cfa5b3fee6cbd8a4569137aa7bb1c2e374b207bc`
- `sdkconfig`: `e50abbcb291b121fe26f3fa15937b8a8773e1e86073f6cc86be93bcfef3c4ea1`
- `toolchain/cxxflags`: `6f5c8f34fea1c30133f2a288d2eaf13237b41406edeacd6fcfcd936a13e7ada1`
- `toolchain/ldflags`: `0882bd89337f1e7949a99b6d96b1fff733639561359a71d6f0507168ac7c42dc`

### Reported SDK recursive checkout status (28 records, public paths / Git object identities)

```text
 24c60e243580c7868f4334a1ba3123481fe1aa48 components/bootloader/subproject/components/micro-ecc/micro-ecc (24c60e2)
 e4281c149690558467f75137d64bd5334076e7e1 components/bt/controller/lib_esp32 (e4281c1)
 6a5c0b8bfca1a2e984e89431b8ebf9b521dad5ea components/bt/controller/lib_esp32c2/esp32c2-bt-lib (6a5c0b8)
 0a08c4b32f3666003080b662a1a61794da24ff0f components/bt/controller/lib_esp32c3_family (heads/master)
 0b5cb2d7cfb4078e951da36a695bc4fb37e52391 components/bt/controller/lib_esp32c5/esp32c5-bt-lib (0b5cb2d)
 a00f2d0a19c54b9ca31358754fbb8b9a08cbb92c components/bt/controller/lib_esp32c6/esp32c6-bt-lib (a00f2d0)
 71685bf7530058c468ec9e28b2eebbe71df88741 components/bt/controller/lib_esp32h2/esp32h2-bt-lib (71685bf)
 670621ca1db7882375fedc42b1001eb0ee960c04 components/bt/controller/lib_esp32h4/esp32h4-bt-lib (670621c)
 461f4cbeb67ced6a8e7f3bcf377b04dd78b2adb8 components/bt/controller/lib_esp32s31/esp32s31-bt-lib (461f4cb)
 87b6200ba5c1daac89860348f7fce54c318a3de1 components/bt/esp_ble_audio/lib/lib (87b6200)
 8b693178d76ec2578abf46aec53c2fb895b63df7 components/bt/esp_ble_mesh/lib/lib (heads/main)
 544bb668add673bc8ab66877773cfa86067df1ea components/bt/host/nimble/nimble (544bb66)
 eeecc49ce8af123cf8ad40efdb9673e37b56230f components/cmock/CMock (eeecc49)
 71b47be7c950f1bf5f7e5303779fa99a16224bb6 components/cmock/CMock/vendor/c_exception (71b47be)
 cf949f45ca6d172a177b00da21310607b97bc7a7 components/cmock/CMock/vendor/unity (cf949f4)
 c758e7b56e0fa22177a0539796e1df59978dc322 components/esp_coex/lib (c758e7b)
 20f1db053a0e6cb9f1c09d255c43bf42483041d0 components/esp_phy/lib (20f1db0)
 ec08f0cee472c46e9e9c2c5f8180f74653e8c2dd components/esp_wifi/lib (ec08f0c)
 2867f6883a12920b1969ff9624c0ab0e4185c2ce components/heap/tlsf (2867f68)
 c6f2f878e7b0f86033214b85547d579be43351e3 components/lwip/lwip (c6f2f87)
 ce3f3485a121c100f58f36d700cb35b060f6e866 components/mbedtls/mbedtls (ce3f348)
 4dd715391cfb2cf4d06825a17294514024e4dc12 components/openthread/lib (4dd7153)
 43cc05a9bcf780bd758bad53d897e2d88cf8cb75 components/openthread/openthread (43cc05a)
 e185d7fd85499c8ce5ca2a54f5cf8fe7dbe3f8df components/openthread/openthread/third_party/mbedtls/repo (e185d7f)
 457996474728cb8e968ed21953b72f74d2f536b2 components/openthread/openthread/third_party/mbedtls/repo/framework (4579964)
 abc67a11c6db271bedbb9f58be85d6f4e2ea8389 components/protobuf-c/protobuf-c (abc67a1)
 ad902cadceb39d0825a97e25ecb5867641f606ba components/spiffs/spiffs (ad902ca)
 bf560290f6020737eafaa8b5cbd2177c3956c03f components/unity/unity (bf56029)
```

## Scope and next step

B02 owner verified SDK access/source and active esp32 qualification compile/link/structural audit obstacle resolved for the exact commit; package archive and installed tool lock, full product composition, all target include/ABI checks and measured optimization remain OPEN. WP01.07 and WP02.01/.02/.04/.05/.06/.08/.09/.13 have partial real compile/config/audit evidence, not DONE (C ABI, actual hardware, full bootloader and signed/padded sizing unverified). Report flags unchanged: `flash_authorized=false`, `bootloader_full_validation=NOT RUN`, `reference_board_qualification=NOT RUN`, `product_qualification=NOT RUN`, `signed_padded_size_gate=NOT RUN`, `toolchain_package_lock=NOT RUN`, `sdk_and_output_authenticity=NOT ATTESTED`, `ELF_to_BIN_content_equivalence=NOT ATTESTED`. No physical operations or release/merge. Current 83 unrelated host mutation registration names and Clang remain unrun at current source, CI/HIL and all applicable physical/HA/TLS/WLED/soak/size gates remain open. Next actual read-only candidate-tool/dependency qualification and broader portable native composition compilation, preserving explicit non-product boundary.
