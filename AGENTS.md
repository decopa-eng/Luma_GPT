# LUMA_GPT çalışma sözleşmesi

Bu depo proje sahibinin bağımsız inceleme ve geliştirme hazırlığı alanıdır. Ürün otoritesi decopa-eng/Luma ve kullanıcının bağlayıcı kararlarıdır. Bu deponun önerileri kendiliğinden ürün ADR'si, kabul sonucu veya release yetkisi olmaz.

1. Her oturumda önce CURRENT.md ve açık bulguları oku; görev için ilgili upstream HEAD, ADR, kaynak ve testleri doğrula.
2. Sabit commit ve dosya referansı olmadan bulguyu doğrulanmış olarak kaydetme. Mekanik envanter, anlamsal kod incelemesi, eski kanıt kaydı ve yeni test ayrı tutulur.
3. Üründe modern C++20, native ESP-IDF, LMA 2.0, sınırlandırılmış kaynak, açık sahiplik, güvenli OFF, yerel mikrofon onayı ve no-cloud ilkeleri korunur. Geçerli teknoloji/donanım kararlarını upstream ile doğrula.
4. Gereksiz test/iş/rapor tekrarlarından kaçın. Risk temelli hedefli regresyon seç; ölçülmemiş performansı ve yürütülmemiş testi PASS sayma.
5. Fiziksel yazma, eFuse, enerji verme, üretim provisioning ve release ayrı onay ve güvenlik koşullarına tabidir. Ham PCM, cihaz yedeği, sır, anahtar, kişisel cihaz kimliği depoya koyma.
6. Bulgu kimlikleri kalıcıdır; durum değişiminde tarih, upstream commit ve kanıt kaydet. Tarihsel bulguyu sessizce silme.
7. Luma_GPT için verilen yazma yetkisi ana Luma deposunu değiştirme yetkisi değildir. Bu aşama öğrenme ve denetimdir.

8. Kullanıcı 2026-12-29: tam indeks, kesin tek tur ataması ve devir. Aktif [LGRP-002](review/WORK-PLAN.md), [STATE](review/STATE.json), [HANDOFF](review/HANDOFF.md), [exact plan](review/plan-v2/INDEX.json). LGRP-001 tarihsel.
9. Claim id/owner/exact HEAD/CAS, exact checkpoint/record/ledger ve readback zorunlu. Kısmi kredi yok, stale claim açık devir. Faz gate, upstream delta, [denetleyici](tools/check_review.py) mekanik. Ürün testleri ayrı talimat ve gereklilik dışında NOT_RUN.

10. Yeni kullanıcı talimatı 2026-12-29: [LGRP-PREP-10](review/preparation/STATE.json) hazırlık süreci önce. STATE.execution_paused=true iken LGRP-002 READ/GATE başlatma; P10 kabulü/freeze sonrasında active plan yürüt. Kaynak otoritesi inceleme için immutable [baseline](review/baseline/manifest.json) bu depoda, upstream canlı kaynak yalnız delta. Kullanıcının 10 hazırlık turu talebi ayrı sayaç. Tur sayısını azaltma uğruna aşırı yükleme yok; kesin başarı sayısı ve engeller ayrı. Ücretsiz standard GitHub runner yetkili, ücretli yok; gereksiz runner/test yok. Upstream source CI çalıştırma, kaynakları değiştirme, ürün/cihaz/release işlemi yok.

11. P07: Aktif hazırlık otoritesi [preparation STATE](review/preparation/STATE.json); LGRP-002 eski scaffold, LGRP-004-CANDIDATE [execution STATE](review/execution/STATE.json) PAUSED. [Atomik devir](review/execution/HANDOFF-PROTOCOL.md) ve [transaction planner](tools/review_transaction.py) geçerli hazırlık sözleşmesi. P10 gerçek freeze olmadan yürütme yok. Her işlem exact HEAD/revision/unit/claim, tek CAS commit, readback. Yetkili devir onayını gerçek kullanıcı/atanmış yetkiliye bağla; metin tek başına yetki değil. Uncommitted work tekrar edilir. P08 connector adapter/CI, P09 proof, P10 freeze.

12. P08: [Automation protocol](review/automation/PROTOCOL.md), [policy](review/automation/POLICY.json). Use verified local gateway or explicit request-only read-only bridge; exact frame length/SHA256, exact proposal tree/parent, CAS non-force and readback. Standard free runner only, no recurrent jobs, no imported source execution. P09 isolated rehearsal; P10 freeze before real execution. No secrets in committed requests. No false credit from source transport.

13. P09: [Rehearsal](review/automation/REHEARSAL.md). Before DONE query all due obligations; use explicit derive_mechanical_fields for verified union/input/gate fields. Semantic facts and issue dispositions are agent-authored. Fixture credit never enters real ledger. P10 independent freeze acceptance before actual execution.

14. P10 supersedes prior execution pointers: [FREEZE](review/execution/FREEZE.json) ACCEPTED, LGRP-004 active [STATE](review/execution/STATE.json) and [HANDOFF](review/execution/HANDOFF.md) only. Immutable index retains candidate label; legacy review/STATE.json remains paused permanently. Each new turn read live HEAD/state, one exact successful unit, bounded gateway/claim/proposal/CAS/readback; no semantic credit from preparation. D0002 pending delta separate, no scope admission. No upstream/product write or test authority.
