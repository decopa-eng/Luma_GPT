# Host kanıt güvenilirliği — kaynak bazlı inceleme

2026-12-29, upstream c58c97656f242bb959449073ae957992fd2adf31. Canlı üç dal SHA'sı önceki snapshot ile eşleşti. Yerel geliştirme ZIP CRC PASS, commit yorumu eşleşti; aşağıdaki altı dosyanın arşiv ve çalışma kopyası baytları eşleşti. Bu yeni statik incelemedir; CMake, CTest, compiler, firmware veya cihaz testi yürütülmedi.

## LG-008 — optional Clang, sözleşme ile sonuç ayrımı

[Runner L252-L304](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tools/run_host_qualification.py#L252-L304): GCC zorunlu; Clang bulunamazsa veya --gcc-only seçilmişse NOT RUN. [L315-L323](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tools/run_host_qualification.py#L315-L323): source_unchanged && gcc PASS && clang (PASS veya NOT RUN) genel PASS üretir. Bu bilinçli optional politika, tek başına defect değil. İki derleyici yeterliliği isteyen tüketici açık ayrı alanları kontrol etmeli. Receipt native/physical/product NOT RUN. [L120-L134](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tools/run_host_qualification.py#L120-L134) JUnit tam isim çoklu kümesi, failure/error/skipped ve durum alanlarını denetliyor; [L209-L227](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tools/run_host_qualification.py#L209-L227) tüm kayıtların grup kapsamını denetliyor. Python testinin içindeki unittest skip ise üst seviyede CTest çıkış kodu 0 olarak görülebilir; iç sonuçlar ayrıca incelenmeli. Geçmiş host receipt'leri bu turda yeniden yürütülmedi.

## LG-009 — fail-open olasılığı: Python optimizasyonu

[environment L166-L177](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tools/run_host_qualification.py#L166-L177) os.environ kopyalar, belirli IDF/compiler/sanitizer değişkenlerini kaldırır, PYTHONOPTIMIZE'i kaldırmaz. [host_suite L188-L216](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tools/run_host_qualification.py#L188-L216) aynı env ile CMake ve CTest çalıştırır. [unit L72-L83](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tests/unit/CMakeLists.txt#L72-L83) ve [qualification L17-L23](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tests/qualification/CMakeLists.txt#L17-L23) Python3_EXECUTABLE ile doğrudan çalıştırma, optimizasyon engeli yok. [Ortam testi L91-L95](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tests/qualification/test_run_host_qualification.py#L91-L95) PYTHONOPTIMIZE senaryosu içermiyor.

ZIP içindeki tests/unit/*.py üzerinde Python ast.parse + ast.walk + ast.Assert sayımı: 39 dosya / 47 Assert düğümü. [intent journal mutants L39-L46](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tests/unit/test_intent_journal_mutants.py#L39-L46) replacement tekillik, beklenen test satırı ve mutantın tam beklenen hata sonucunu assert ile doğruluyor. Python -O / PYTHONOPTIMIZE pozitif olduğunda assert kodu kaldırılır. Compile başarılı fakat mutant hayatta kalırsa bu oracle devre dışı kalabilir. ADR0079 kapsamında exact assertion, nonempty mutant ve gate koruması önemlidir.

Karar: OBSERVED kaynak riskidir; geçmiş çalıştırmada PYTHONOPTIMIZE bulunduğu veya yanlış PASS gerçekleştiği gösterilmedi. İleride düzeltme: ortamı sanitize et, kritik doğrulama kontrollerini explicit fail'e çevir, doğrudan CTest çalıştırmasında da fail-closed koruma. Hedefli regresyon: env fixture, inert mutant hayatta kalma senaryosu, optimize edilen yorumlayıcıya karşı fail-closed. Bütün 192 testi sırf bu statik bulgu nedeniyle yeniden koşma; değişiklik kapsamına göre karar ver.

## LG-010 — ortak kayıtlar ve gerçek fark

[Unit CMake L250-L258](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tests/unit/CMakeLists.txt#L250-L258) dört disjoint root mutant kaydını genişletir; statik add_test/luma_contract_test sayımı ve bu döngünün açılımı 192 unit, 19 qualification, 19 ortak ad. [Unit L434-L448](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tests/unit/CMakeLists.txt#L434-L448), [L618-L640](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tests/unit/CMakeLists.txt#L618-L640), [qualification L9-L47](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tests/qualification/CMakeLists.txt#L9-L47) karşılaştırması: 18 ortak Python komutu aynı kaynak giriş noktası (path ifadeleri çözülünce); core_mutants ayrıca compiler parametresini alır. Ortak qualification_core_test aynı iki C++ kaynağını derler, ancak qualification -pedantic ve koşulsuz sanitizer kullanır; unit sanitizer seçeneğe bağlı, host runner ON geçiriyor. Dolayısıyla 19 ortak kayıt kesin, 19'un tamamı gereksiz iddiası kesin değil. 211 planlanan kayıt/derleyici, 192 farklı ad; iki derleyici 422 planlanan kayıt, 384 compiler/name çifti. Bu yürütülmüş sonuç değil.

Ortak adlar: qualification_audit_mutants, qualification_build_boundary, qualification_core_mutants, qualification_core_test, qualification_esp_dsp_qualification, qualification_evidence_batch, qualification_libc_comparison, qualification_native_dependencies, qualification_native_direct_edges, qualification_native_header_manifest, qualification_native_image_content, qualification_native_research_batch, qualification_native_runtime_archives, qualification_native_symbols, qualification_output_audit, qualification_reference_oracle, qualification_run_host_qualification, qualification_sdk_abi_probe, qualification_toolchain_packages.

Öneri: standalone qualification desteğini koru. Gerçek compile argv, CTest command, çalışma dizini ve çevre eşdeğerliğini kanıtladıktan sonra tam host runner'da tek yürütme veya kanıtla yeniden kullanım değerlendir. -pedantic kapsamını koru; registry/JUnit eksiksizliği gate'ini gevşetme.

## LG-013 — recovery testi otomatik kapsamı

Tüm geliştirme ZIP'indeki .py/.yml/.yaml/.txt/.cmake dosyaları üzerinde test_recover_host_checkout adının literal referans taraması, iki CMake kayıt listesiyle karşılaştırıldı. Otomatik referans bulunmadı. Dinamik veya dış çağrı olasılığı dışlanamaz. [Test L41-L125](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/tests/qualification/test_recover_host_checkout.py#L41-L125) 12 unittest metodu; L95-L115 iki compiler/CMake/Ninja olan ortamda inert fixture orkestrasyonu. [EV-HOST-123 L23-L25](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/docs/validation/EV-HOST-123-exact-source-recovery.md#L23-L25) 11/11 geçmiş manuel PASS; CMake orchestration yürütülmemiş. [EV-HOST-097](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/docs/validation/EVIDENCE_INDEX.md#L1402-L1405) daha eski 12/12 manuel PASS. Bunlar tarihsel kanıttır, güncel otomatik coverage değildir. Desteklenen aracın değişikliği halinde hedefli regression veya açık per-tool test planı eklenmeli; bütün ürün testlerine körlemesine eklenmemeli.

## Sabit kaynak dosyası SHA-256

| Dosya | SHA-256 |
|---|---|
| tools/run_host_qualification.py | 2db211a8354d8dfe60f5d7c0c1ef497d1b669d9d380ab5aefa9c7d8005f6de4b |
| tests/unit/CMakeLists.txt | 0d4ac8008b57454e232695555ebd92b5e77421763ac98a9f6fef3b272dbd38d6 |
| tests/qualification/CMakeLists.txt | c4d909f3ae2f4cb2c7222478693b8a4f204fa64efa146fc6d3be707bc84d3b5b |
| tests/unit/test_intent_journal_mutants.py | 2872c894de0170a38ff599ea9d19b3bf386560762f866bba19748558783486f1 |
| tests/qualification/test_run_host_qualification.py | da483c9a4f0d46c772ede2c242c913c9a48cc61428e389097e8453b71a2abda6 |
| tests/qualification/test_recover_host_checkout.py | e69d83d1568b082490c7ea562f1a4321d838a258adb3e1402e8e1999a1368971 |

Sonuç: statik bulgular kaydedildi, çözüm ve runtime doğrulaması açık. Ana Luma değişmedi.
