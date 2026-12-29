# 10 turluk plan sağlamlaştırması

Kullanıcı talimatı 2026-12-29: kaynak ZIP'lerini kendi Luma_GPT depomuzda izole et; ana Luma gelişmeye devam eder; tur sayısı azaltma hedefi yok. Planı 10 ayrı turda denetle; kesin kaynak kapsamı, gerçekçi paket, deterministik ilerleme ve anında devir. Ücretsiz GitHub-hosted runner yetkili, ücretli runner yok.

[STATE.json](STATE.json) hazırlık turları için ayrı otorite. [Mevcut inceleme STATE](../STATE.json) LGRP-002 şimdilik dondurulmuş, 0/382; hazırlık bitmeden anlamsal paket yürütme yok. Hazırlık ve inceleme turu sayaçları karıştırılmaz. Baseline manifest [burada](../baseline/manifest.json). Her hazırlık turu tek kayıt, gerçek acceptance ve sonraki sıra; açık engel varsa kapanmaz. Gelecekte upstream değişiklikleri ayrı delta kapsamı; sabit baseline sonu hesaplanabilir, gelecekteki bilinmeyen değişikliklere kesin toplam uydurulmaz.

Kaynaklar `sources/LB-2026-12-29-01/{dev,main,validation}/` altında; root .github dışında arşiv CI dosyaları yürütülmez. Orijinal ZIP sıkıştırılmış kapsayıcı baytları değil birebir açılmış dosya içeriği saklanır. ZIP SHA256 kimliği, Git tree ve her dosya SHA256 içeren manifest digest'leri kaydedildi. Lisans durumu ayrı inceleme konusu; kullanıcı kendi public repo içeriğinin çalışma reposuna aktarımını açıkça yetkilendirdi. Harici dağıtım lisansı çıkarımı yapılmaz.

P01 tamamlandı: [kayıt](rounds/P01.md), [runner](https://github.com/decopa-eng/Luma_GPT/actions/runs/52507513665), [exact import](https://github.com/decopa-eng/Luma_GPT/commit/bb2d661833d1017ec67851d3490223ba887fccfc). Sıradaki [P02](STATE.json). Aktarım workflow'u kapatılıp manual read-only verifier yapıldı; write import tarihçede.

P02 DONE: [kanıt](rounds/P02.md), [sabit kapsam](../baseline/SCOPE.json), [runner](https://github.com/decopa-eng/Luma_GPT/actions/runs/52508598174), [delta policy](../delta/POLICY.md). 14 fixture ve 769 exact provisional source slice PASS. Aktif hazırlık pointer P03. 8 tur kaldı.

P03 DONE: [kanıt](rounds/P03.md), [LGRP-003 candidate](../plan-v3/INDEX.json), [runner](https://github.com/decopa-eng/Luma_GPT/actions/runs/52511543612). 1366 aday paket; 12 fixture ve exact source workload/coverage + deterministic regeneration PASS. P04 sıradaki, 7 tur kaldı. P10 öncesi yürütme yok.

P04 DONE: [kanıt](rounds/P04.md), [authority](../dependencies/AUTHORITY.md), [ordering overlay](../dependencies/ORDERING.json), [22 cross-review topics](../dependencies/CROSS-REVIEW-ASSIGNMENTS.json), [runner](https://github.com/decopa-eng/Luma_GPT/actions/runs/52512764915). 11 fixture and deterministic index PASS. P05 next; 6 prep turns remain. All execution paused.

P05 DONE: [kanıt](rounds/P05.md), [acceptance assignments](../acceptance/INDEX.json), [contract](../acceptance/CONTRACT.md), [deliverables](../acceptance/DELIVERABLES.json), [runner](https://github.com/decopa-eng/Luma_GPT/actions/runs/52514603564). 1761 provisional units, 14 fixtures and deterministic regeneration PASS. P06 next, 5 prep turns remain. All execution paused.

P06 DONE: [kanıt](rounds/P06.md), [exact candidate](../execution-candidate/INDEX.json), [forecast](../execution-candidate/FORECAST.json), [ledger](../execution/CONTRACT.md), 19+11 fixtures PASS. P07 next; 4 prep turns remain. No execution before P10.

P07 DONE: [kanıt](rounds/P07.md), [devir protokolü](../execution/HANDOFF-PROTOCOL.md), [runner](https://github.com/decopa-eng/Luma_GPT/actions/runs/52522345048). 52 final targeted fixtures PASS. P08 next; 3 prep turns remain. No execution before P10.

P08 DONE: [kanıt](rounds/P08.md), [automation protocol](../automation/PROTOCOL.md), [policy](../automation/POLICY.json), [gateway run](https://github.com/decopa-eng/Luma_GPT/actions/runs/52530813877), [bridge run](https://github.com/decopa-eng/Luma_GPT/actions/runs/52531326578). 16 targeted tests, actual bounded source transport PASS. P09 next, 2 prep rounds remain. No execution before P10.

P09 DONE: [kanıt](rounds/P09.md), [rehearsal](../automation/REHEARSAL.md), [runner](https://github.com/decopa-eng/Luma_GPT/actions/runs/52537251542). 31 tests, six-unit isolated chain, six negative cases PASS. P10 next; 1 prep round remains. Actual execution PAUSED.

P10 DONE: [kanıt](rounds/P10.md), [freeze](../execution/FREEZE.json), [active STATE](../execution/STATE.json), [handoff](../execution/HANDOFF.md), [runner](https://github.com/decopa-eng/Luma_GPT/actions/runs/52538485142). 10/10 preparation complete; 1761 frozen units, initial 0 real DONE; execution READY. Historical candidate generation labels retained, freeze authority.
