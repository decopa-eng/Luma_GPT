# LUMA — Açık engeller ve kararlar

2026-12-13 · Kullanıcı onaylı iş planı · Başlangıç main: `d6d2bfa3a5e806b286452d76dfb66a5087995b71`. Yalnız planlama yetkisi; üretim kodu/build ve donanım/release yetkileri ayrı.

Plan kaydı engelleri kapatmaz. Risk asıl kaydı [R01–38](../research/RISK_REGISTER.md); burada iş akışını etkileyen aksiyonlar bulunur. Her kapanış gerçek evidence/karar ve varsa kullanıcı izni gerektirir. İzin yokluğu genel araştırma/planlamayı engellemez.

| ID | Açık engel | Etkilenen iş/gate | Gerekli çözüm / sahibi | Bağımsız yapılabilir iş |
|---|---|---|---|---|
| B01 | Üretim kodu ve gerçek build başlangıç yetkisi | WP02–13 | Kullanıcı açık yetki; bu plan onayı değil | WP01 plan/ortam envanteri |
| B02 | SDK/toolchain/component lock ve gerçek araç erişimi | WP02/03, T01–08 | Geliştirme ortamı ve kaynak/hash/ABI gerçek build | Contract ve fixture tasarımı |
| B03 | DEV-02 fiziksel kart/pin/order code ve yedek | WP05, A01/A29/A30 | Cihaz bazlı pasif kimlik, foto/pin, iki 4MiB backup ve hash | Fail-closed host profil |
| B04 | DEV-01 bildirilen çift yedek gerçek dosya/restore doğrulaması | WP05, A29 | Yerel manifest, ayrı yetkili restore; bildirilen SHA eşitliği dosya doğrulaması değil | Host recovery model |
| B05 | LED/mic lotu, PSU/kablo/level shift ve bağımsız koruma, lab/instrument | WP05/06/07/13, A02/A04/A14/A25/A27 | Yetkili fiziksel setup, güvenli ölçüm | Virtual LED/mic/fault fixtures |
| B06 | TLS trust bootstrap, time/CA/ownership | WP04/09/10, A07/A20 | Güvenli pairing/trust tasarımı ve gerçek test; plaintext fallback yok | Threat model |
| B07 | Lisans, rights holder, provenance, SBOM/advisories | WP01/02/12/16, A26 | Hak sahibinin lisans kararı, bağımlılık/lisans ve dağıtım denetimi | Kaynak kökeni envanteri |
| B08 | HA/broker sürüm ve gerçek test ortamı | WP10/13, A20 | Pinned min/current version, real instance, scoped TLS/ACL | Discovery schema ve host fixtures |
| B09 | Gerçek CI, source guard ve branch protection yetkisi | WP03, A26/A28 | Uygulanabilir CI, negatif fixture, required checks/ruleset doğrulaması | Plan/host testleri |
| B10 | Flash/eFuse/secure boot/provisioning/secret key/release izinleri | WP05/12/13 | Ayrı işlem bazlı kullanıcı onayı, yedek/recovery, key custody | OTA manifest ve cut model |
| B11 | İki hedef mixed load/optical/power/WLED matched bench | WP13, A25/A27/A28 | Gerçek araç, cihaz ve eş koşul testleri | Bench protokol/threshold |
| B12 | Browser/tooling ve gerçek UX/erişilebilirlik | WP09/13, A12/E10 | Erişilebilir gerçek test ortamı; sınırlamalar raporlanır | Host UI/contract design |
| B13 | Support lifetime, release channel, vulnerability policy | WP16/13 | Hak sahibi kararı public release öncesi | Politika taslağı |
| B14 | Eski belge senkronizasyonları | WP01 | SDK aday ve F21/HA aralığı bu plan commit'inde güncellenir; diğer çelişkiler kanıtla açılır | Plan denetimi |

B14 yalnız burada belirtilen iki metin senkronizasyonu için plan commit'iyle çözülmesi beklenen kalemdir; uzak içerik doğrulaması gerekir. Diğer bütün engeller OPEN; fiziksel doğrulama yoksa HIL/ürün kapıları NOT RUN. İstek üzerine tekrar tekrar kullanıcıdan erişemeyeceği laboratuvar talep edilmez; bağımsız yetkili iş sürdürülür.
