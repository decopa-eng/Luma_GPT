> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/03-wled-security-reliability.md).

# 03 — WLED güvenlik ve güvenilirlik denetimi

## Kapsam ve kanıt düzeyi
Stable v16.0.1 üzerinde statik kaynak incelemesi, ilgili main fonksiyonlarıyla karşılaştırma. Öncelikler mühendislik değerlendirmesidir, CVSS değildir. Uzaktan exploit, RCE veya sistematik penetration test doğrulanmadı. Önceki raporda CVE-2026-71264, CVSS 8.2, 5 Ağustos 2026 olarak anılmıştır; bu arşivleme sırasında bağımsız kayıt doğrulaması yapılmadı. [NVD kaydı için kontrol adresi](https://nvd.nist.gov/vuln/detail/CVE-2026-71264). Bu nedenle CVE kimliği ve puanı teyit edilmeden resmi bulgu olarak kullanılmamalıdır. Aşağıdaki kaynak gözlemleri ayrı değerlendirilir.

## Güvenlik bulguları
| ID | Öncelik | Gözlem | Öneri |
|---|---|---|---|
| SEC-01 | Yüksek | global correctPIN, client bazlı session değil; yaklaşık 15 dk timeout | per-client/per-request auth, token, expiry, logout |
| SEC-02 | Yüksek | config JSON okuma ile değiştirme arasında auth farkı; SSID, parola uzunluğu/metadata; plaintext parolaların tümü ifşa edilmiş değil | admin-only export, sanitized info |
| SEC-03 | Orta-yüksek | HTTP/WS normal lighting state değişimi auth gerektirmiyor | opsiyonel control role, admin ayrı |
| SEC-04 | Orta-yüksek | wildcard CORS | same-origin varsayılan, explicit allowlist, auth bağımsız |
| SEC-05 | Orta-yüksek | restart GET handler admin auth olmadan reboot flag set | authenticated POST, rate limit, CSRF savunması |
| SEC-06 | Orta | wsec.json uygulama katmanında plaintext credential | tüm dosya yollarını koru, flash encryption/secure storage değerlendir |
| SEC-07 | Araştırma adayı | OTA metadata/hash kontrolü publisher signature garantisi değil | signed images, trusted key, secure boot, rollback, board-specific review |

Kaynaklar: [wled.h](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled.h#L585-L587), [util.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/util.cpp#L481-L487), [JSON config](https://github.com/wled/WLED/blob/v16.0.1/wled00/json.cpp#L1310-L1370), [HTTP](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_server.cpp#L405-L464), [WS](https://github.com/wled/WLED/blob/v16.0.1/wled00/ws.cpp#L23-L75), [CORS](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_server.cpp#L339-L344), [restart](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_server.cpp#L396-L399), [wsec](https://github.com/wled/WLED/blob/v16.0.1/wled00/cfg.cpp#L1326-L1368), [OTA](https://github.com/wled/WLED/blob/v16.0.1/wled00/ota_update.cpp).
Risk: LAN client, browser, UDP/MQTT, local serial, config/flash, usermods. UDP protokollerinin auth içermemesi tek başına firmware açığı sayılmaz. Browser private-network politikaları erişimi etkiler. Flash encryption etkinliği cihaz build'ine bağlıdır.

## Hatalar ve önerilen düzeltmeler
| ID | Kaynak | Gözlem ve etki |
|---|---|---|
| BUG-01 | [upload](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_server.cpp#L196-L226) | File open ve write dönüşünün kontrol edilmemesi, eksik dosyada başarı, config restore/restart ve önceki dosyanın kaybı riski. Yüksek. |
| BUG-02 | [cfg save](https://github.com/wled/WLED/blob/v16.0.1/wled00/cfg.cpp#L822-L840) | File açılamadığında da configNeedsWrite=false; serializeJson byte count ve backup sonucu kontrol edilmiyor. Yüksek. |
| BUG-03 | [Copy Segment](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.cpp#L144-L151) | Invalid/self source fallback fade sonrası return yok. getSegment out-of-range durumda main segment fallback yaptığı için OOB kanıtı değil. Orta. |
| BUG-04 | [allocateData](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L149-L190) | Eski allocation release sonrası yeni allocation fail, null data ile stale _dataLen; bookkeeping etkisi test edilmeli. Orta. |
| BUG-05 | [pixel access](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.h#L895-L959), [buffer allocation](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L1309-L1316) | show null check var, bazı accessors yok; caller invariants tam izlenmedi. Koşullu crash adayı, uzaktan tetiklenebilirlik kanıtı değil. |

Düzeltme yaklaşımı (örnekler, derlenmedi):
- upload: request-specific state, open kontrolü, write(data,len)==len, bounded size, temporary file, validate, kontrollü commit/rename, failure cleanup. LittleFS power-loss semantiğini test et; başarılı rename otomatik olarak atomiklik garantisi değildir.
- config: measureJson/serializeJson count karşılaştır, flush/close/validate, backup sonucu, yeni nesil config+secrets uyumu; configNeedsWrite yalnız complete başarıda temizle; rate-limited retry.
- Copy Segment: invalid source/self koşulunda fadeToBlackBy(5); return;.
- allocation: free -> accounting decrement -> pointer=nullptr ve _dataLen=0 -> allocate -> yalnız başarıda length/accounting güncelle.
- accessors: buffer ve index check, mapping sonucu bounds; hot path performansı ölçülmeli.
- main karşılaştırmasında bu örüntüler veya benzerleri görüldü, kesin sürüm status'u için immutable commit üzerinden tekrar kontrol et. [Main hardening instructions](https://github.com/wled/WLED/blob/main/docs/hardening.instructions.md).

## Pozitif önlemler
Shared JSON lock, PIN cooldown/expiration, OTA lock/subnet checks, ayrı secrets config, DDP length validation, GPIO ownership, bootloop recovery, allocation fallback, backup, heap recovery. Bunlar defense-in-depth; tam auth veya imza doğrulaması yerine geçmez.

## Test matrisi
T01 independent admin sessions; T02 protected config unauthorized deny; T03 unauthorized restart deny; T04 file open fail; T05 partial write preserve old file; T06 failed save remains pending; T07 invalid source returns; T08 forced allocation failure pointer/length consistency; T09 absent framebuffer safe; T10 malformed JSON; T11 invalid maps; T12 interrupted OTA; T13 concurrent HTTP/WS; T14 repeated transitions memory stability; T15 power failure during save. Ek: DDP offset/length, fragmented WS, GIF/font malformed inputs, recursive presets, file path normalization, usermod resource ownership, dependency audit. Host ASan/UBSan, Cppcheck/Clang, PlatformIO Test, fuzzing on isolated development target, HIL. Hiçbiri bu raporda çalıştırılmadı.

## Deployment
Private IoT VLAN, guest/public deny, HA/management approved allow, VPN remote, MQTT ACL, unused services off, unique settings PIN/AP creds, OTA lock, backups. DNS/NTP gerektiğinde izin. Kablolu güç koruması bağımsız olmalı. Öncelik: network isolation ve küçük bug fixes; transactional persistence; authorization redesign; signature/secure boot; regression tests. Güvenlik-kritik aydınlatma bağımsız koruma gerektirir.
