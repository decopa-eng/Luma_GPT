> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/07-wled-related-projects.md).

# WLED ile İlişkili GitHub Projeleri (Araştırma Sonuçları)

**Veri toplama tarihi:** Aralık 2026 itibarıyla günceldir. Bu raporda yalnızca GitHub üzerindeki doğrudan WLED ilişkili projeler incelenmiş; resmi [wled/WLED](https://github.com/wled/WLED) deposu ve yönlendirmeleri (Aircoookie/WLED) dışında bırakılmıştır. Fork’lardan çoğu benzer oldukları için ele alınmamış, özgün işlev ekleyen veya farklılaştıran projeler vurgulanmıştır. Aşağıda kategorilere göre öne çıkan projeler listelenmekte, işlevi, WLED ile ilişkisi, yıldız sayısı, son güncelleme, lisans ve geliştirme durumu belirtilmektedir. Parçalanan veya güncel olmayan projeler “archived” (artık geliştirilmiyor/terk edilmiş) olarak işaretlenmiştir. Kaynakça parantez içi bağlantılarla gösterilmiştir.

## Ses-Tepkili ve Gelişmiş WLED Sürümleri
- **athom-tech/Sound-Reactive-WLED** (★87) – WLED’in ESP32 sürümüne yönelik **ses tepkili özellikler** ekleyen bir fork. Çoklu dijital/analog mikrofon girişleri ve ses frekanslarına göre görsel efektler sunar[^84-239][^85-13]. Lisansı MIT’dir; ESP8266 desteği veda etmiştir. Aktif olarak geliştirilmektedir (v0.13.3 sürümü) ve WLED’in upstream özelliklerini içerir.
- **MoonModules/WLED-MM** (★437) – WLED’in 0.14 sürümü üzerine ek özellikler (2D efektler, SES TEPNİLİ ARAYÜZ, vb.) ekleyen bir fork[^93-244][^93-303]. Atuline adlı topluluk tarafından geliştirilen bu sürüm, WLED’in resmi sürümünü genişletir. Lisansı EUPL‑1.2’dir[^93-259] ve halen aktif olarak güncellenmektedir.

## Kontrol Uygulamaları

### Mobil Uygulamalar
- **Moustachauve/WLED-App** (★183) – *Resmi WLED mobil uygulaması* (Android/iOS)[^94-289][^94-315]. Kotlin Multiplatform ile geliştirilmiştir. WLED aygıtlarını otomatik bulur ve kontrol etmenizi sağlar. Lisansı GPL-3.0’dir[^94-273]. Geliştirmesi sürmekte olup, en son 2026 yılında beta sürüm (v8.1.0) yayınlanmıştır.
- **Aircoookie/WLED-App** (★375) – WLED’in orijinal mobil uygulama deposudur[^46-134][^46-144]. Android/iOS/UWP cihazlar için ışıkları kontrol eder; ancak artık *bakımı yapılmamaktadır* (archived)[^46-197]. Lisansı MIT’dir[^46-138]. Son güncellemeler 2019-2020 civarında durmuştur.

### Masaüstü Uygulamalar
- **w00000dy/WLED-GUI** (★283) – *Çapraz platform* (Windows/Mac/Linux) masaüstü uygulaması[^58-134][^58-151]. WLED cihazlarını tek arayüzde toplar (efekt, palet, segment, önayar kontrolü). Lisansı MIT’dir[^58-143]. Son sürümü 2018’de yayınlanmış olup (v0.7.1) yaklaşık 5 yıldır güncelleme almadığı bildirilmiştir[^61-5]. Bu nedenle artık “archived” sayılabilir.
- **satrik/wledQuickControl** (★30) – *macOS menü çubuğu* uygulaması[^88-132][^89-1]. Ekranın sağ üstünden WLED gücü, parlaklığı hızlıca kontrol etmeye yarar. Lisansı MIT’dir[^88-138]. Aktif geliştirmesi sınırlı; en son 2022’de güncellenmiştir.
- **bangboomben/wled-client** (★9) – *Windows masaüstü istemcisi*[^57-133][^57-152]. Tüm WLED cihazlarınızı tek pencerede gösterir, tepsiden hızlı kumanda sunar. Lisansı EUPL-1.2’dir[^57-146]. Çok kısıtlı kullanıcı sayısına sahiptir; geliştirmesi durağandır.
- **clusterzx/WinLED** (★18) – *Windows için basit WLED istemcisi*[^90-132][^90-148]. Renk ve efekt seçimleri yapmanızı sağlar. Lisansı MIT’dir[^90-142]. Az sayıda güncelleme (6 commit) olduğundan nispeten durgundur.

## Otomasyon ve Entegrasyon Araçları
- **hobbyquaker/node-red-contrib-wled** (★19) – *Node-RED modülü*[^63-151][^63-167]. WLED için düşük kodlu akışlar oluşturmanızı sağlar. JSON API üzerinden WLED’e komutlar gönderir. Lisansı MIT’dir[^63-161]. Son güncellemesi ~7 yıl önce olduğundan artık aktif geliştirmesi zayıftır.
- *Not:* WLED’in kendisi Home Assistant, openHAB vb. sistemlerle gömülü entegrasyonlara sahiptir, ancak bu projelerin ayrı GitHub depoları bulunmamaktadır.

## Efekt/Preset ve Araçlar
- **LedFx/LedFx** (★2.1k) – *Müzik temelli LED efekt motoru*[^77-133][^77-168]. Python ile yazılmıştır; gelen ses verisini işleyerek WLED başta olmak üzere farklı LED cihazlarına gerçek zamanlı efektler gönderir. GPL-3.0 lisanslıdır[^77-148]. Aktif geliştirilmekte olup çok popülerdir (2.1k yıldız).

## Donanım/PCB Projeleri
- **KuglicsL/LED_control** (★10) – *ESP32 tabanlı yüksek akımlı LED sürücü kartı*[^26-18]. Birden çok WS2812B/APA102 çıkışını yönetir ve WLED uyumlu çalışır[^26-18]. Kaynak kodu ve PCB tasarımları GPL-3.0 lisanslıdır[^26-16]. Son güncellemesi 6 commit olup nispeten olgun durumdadır.

## Özet Tablo

| Kategori | Proje ve Açıklama | Yıldız | Lisans | Durum | Son Güncelleme |
|---|---|:---:|:---:|---|---|
| **Ses-Tepkili Fork** | [Sound-Reactive-WLED](https://github.com/athom-tech/Sound-Reactive-WLED): ESP32 için ses tepkili WLED fork (ek özellikler: çoklu mikrofon girişleri, frekans/volüm reaktivitesi)[^84-239][^85-13] | 87 | MIT | Aktif | (v0.13.3, 2023 civarı) |
| **Gelişmiş Firmware** | [WLED-MM](https://github.com/MoonModules/WLED-MM): WLED 0.14 tabanlı fork, ek 2D efektler ve yenilikler içerir[^93-244][^93-303] | 437 | EUPL‑1.2 | Aktif | (Sürekli geliştirilme) |
| **Mobil Uygulama** | [WLED-App](https://github.com/Moustachauve/WLED-App): Resmi Android/iOS uygulaması[^94-289][^94-315] | 183 | GPL-3.0 | Aktif (bakım var) | 2026-11 (Beta) |
| **Mobil Uygulama** | [WLED-App](https://github.com/Aircoookie/WLED-App): Orijinal WLED mobil uygulaması (legacy, güncellenmiyor)[^46-134][^46-144] | 375 | MIT | Arşivlenmiş (bakılmıyor) | 2019-2020 |
| **Masaüstü Uygulama** | [WLED-GUI](https://github.com/w00000dy/WLED-GUI): Çapraz platform (Win/Linux/Mac) WLED kontrol uygulaması[^58-134][^58-151] | 283 | MIT | Terk edilmiş (aktif değil) | 2018-2019 (v0.7.1) |
| **Masaüstü Uygulama** | [wledQuickControl](https://github.com/satrik/wledQuickControl): macOS menü çubuğu uygulaması[^88-132][^89-1] | 30 | MIT | Sınırlı geliştirme | 2022 |
| **Masaüstü Uygulama** | [wled-client](https://github.com/bangboomben/wled-client): Windows masaüstü istemcisi (tray, tek pencere)[^57-133][^57-152] | 9 | EUPL‑1.2 | Nadir güncelleme | – |
| **Masaüstü Uygulama** | [WinLED](https://github.com/clusterzx/WinLED): Windows WLED kontrol istemcisi[^90-132][^90-148] | 18 | MIT | Durağan geliştirme | – |
| **Entegrasyon** | [node-red-contrib-wled](https://github.com/hobbyquaker/node-red-contrib-wled): Node-RED akışları için WLED düğümleri[^63-151][^63-167] | 19 | MIT | Durağan (7 yıldır güncelleme yok) | – |
| **Efekt Motoru** | [LedFx](https://github.com/LedFx/LedFx): Sesle senkronize LED efekt motoru (Python)[^77-133][^77-168] | 2.1k | GPL-3.0 | Aktif | 2026’ta da aktif |
| **Donanım Projesi** | [LED_control](https://github.com/KuglicsL/LED_control): ESP32 tabanlı yüksek akımlı LED sürücü kartı (WLED uyumlu)[^26-18] | 10 | GPL-3.0 | Durağan | – |

*Tablodaki “–” işareti güncel bir verinin bulunamadığını gösterir. “Arşivlenmiş” (archived) veya geliştirilmesi durmuş projeler ilgili açıklama satırında belirtilmiştir. Veriler Aralık 2026 itibarıyla toplanmış olup, GitHub arama sonuçları, proje `README`, sürüm ve commit geçmişi baz alınmıştır. Erişilemeyen veya güncel durum onayı yapılamayan kaynaklar “–” ile işaretlenmiştir. Baştaki kaynak numaraları, ilgili bilginin alındığı GitHub görüntüleme pencereleridir.*

**Kaynaklar:** İncelenen GitHub sayfaları ve resmi WLED dokümantasyonu[^84-239][^93-244][^94-289][^46-134][^58-134][^77-133][^26-18]. Her bilgi parantez içindeki bağlantı ile kaynak gösterilmiştir.

## Dışa aktarma notu

Bu dosya, mevcut araştırma raporunun bütün metnini ve 11 depo içeren özet tablosunu korur. Sohbet içi kaynak işaretleri, taşınabilir Markdown dipnotlarına dönüştürülmüştür. Araştırmanın yıldız, lisans, sürüm ve etkinlik verileri yeniden doğrulanmamıştır. Orijinal raporda bazı tarih ve durum nitelemeleri belirsiz veya tutarsızdır; az sayıda commit, bir projenin olgunluğunu veya terk edildiğini tek başına kanıtlamaz. “Archived” ifadesi de GitHub'ın resmi arşiv durumuyla eş anlamlı kabul edilmemelidir. Mevcut raporun eksiksiz aktarımı, GitHub üzerindeki tüm ilişkili depoların eksiksiz bir envanteri olduğu anlamına gelmez. Araştırmanın ham tarama kayıtları ve raporda yer almayan aday depolar bu dışa aktarmaya dahil değildir. 26 numaralı kaynağın özgün atıf URL'si mevcut değildir; ilgili depo bağlantısı raporun özet tablosundan alınmıştır. Resmi WLED dokümantasyonu için ayrı bir kaynak URL'si raporda verilmemiştir.

## Kaynak dipnotları

[^84-239]: [athom-tech/Sound-Reactive-WLED — README](https://github.com/athom-tech/sound-reactive-wled#:~:text=Sound%20Reactive%20WLED%21%20%F0%9F%8E%B5), özgün kaynak 84, satır 239–247.
[^85-13]: [athom-tech/Sound-Reactive-WLED — Stars](https://github.com/athom-tech/sound-reactive-wled#:~:text=Stars), kaynak 85, satır 13–18.
[^93-244]: [MoonModules/WLED-MM — README](https://github.com/MoonModules/WLED-MM#:~:text=Welcome%20to%20WLED%20MoonModules%21%20%E2%9C%A8), kaynak 93, satır 244–252.
[^93-303]: [MoonModules/WLED-MM — Stars](https://github.com/MoonModules/WLED-MM#:~:text=Stars), kaynak 93, satır 303–305.
[^93-259]: [MoonModules/WLED-MM — License](https://github.com/MoonModules/WLED-MM#:~:text=License), kaynak 93, satır 259–262.
[^94-289]: [Moustachauve/WLED-App — README](https://github.com/Moustachauve/WLED-App#:~:text=Official%20native%20Android%20and%20iOS,Kotlin%20Multiplatform), kaynak 94, satır 289–297.
[^94-315]: [Moustachauve/WLED-App — Stars](https://github.com/Moustachauve/WLED-App#:~:text=Stars), kaynak 94, satır 315–318.
[^94-273]: [Moustachauve/WLED-App — License](https://github.com/Moustachauve/WLED-App#:~:text=License), kaynak 94, satır 273–275.
[^46-134]: [Aircoookie/WLED-App — About](https://github.com/Aircoookie/WLED-App#:~:text=Mobile%20app%20for%20controlling%20and,discovering%20WLED%20lights), kaynak 46, satır 134–142.
[^46-144]: [Aircoookie/WLED-App — Stars](https://github.com/Aircoookie/WLED-App#:~:text=Stars), kaynak 46, satır 144–146.
[^46-197]: [Aircoookie/WLED-App — Warning](https://github.com/Aircoookie/WLED-App#:~:text=Warning), kaynak 46, satır 197–204.
[^46-138]: [Aircoookie/WLED-App — Readme](https://github.com/Aircoookie/WLED-App#:~:text=Readme), kaynak 46, satır 138–140.
[^58-134]: [w00000dy/WLED-GUI — About](https://github.com/w00000dy/WLED-GUI#:~:text=About), kaynak 58, satır 134–142.
[^58-151]: [w00000dy/WLED-GUI — Stars](https://github.com/w00000dy/WLED-GUI#:~:text=Stars), kaynak 58, satır 151–154.
[^58-143]: [w00000dy/WLED-GUI — Resources](https://github.com/w00000dy/WLED-GUI#:~:text=Resources), kaynak 58, satır 143–148.
[^61-5]: [w00000dy/WLED-GUI — sürüm bilgisi](https://github.com/w00000dy/WLED-GUI#:~:text=w00000dy%2FWLED,3), kaynak 61, satır 5–9.
[^88-132]: [satrik/wledQuickControl — About](https://github.com/satrik/wledQuickControl#:~:text=About), kaynak 88, satır 132–140.
[^89-1]: [satrik/wledQuickControl — Stars](https://github.com/satrik/wledQuickControl#:~:text=Stars), kaynak 89, satır 1–4.
[^88-138]: [satrik/wledQuickControl — Readme](https://github.com/satrik/wledQuickControl#:~:text=Readme), kaynak 88, satır 138–141.
[^57-133]: [bangboomben/wled-client — About](https://github.com/bangboomben/wled-client#:~:text=About), kaynak 57, satır 133–138.
[^57-152]: [bangboomben/wled-client — Stars](https://github.com/bangboomben/wled-client#:~:text=Stars), kaynak 57, satır 152–155.
[^57-146]: [bangboomben/wled-client — Readme](https://github.com/bangboomben/wled-client#:~:text=Readme), kaynak 57, satır 146–149.
[^90-132]: [clusterzx/WinLED — About](https://github.com/clusterzx/WinLED#:~:text=About), kaynak 90, satır 132–140.
[^90-148]: [clusterzx/WinLED — Stars](https://github.com/clusterzx/WinLED#:~:text=Stars), kaynak 90, satır 148–151.
[^90-142]: [clusterzx/WinLED — Readme](https://github.com/clusterzx/WinLED#:~:text=Readme), kaynak 90, satır 142–144.
[^63-151]: [hobbyquaker/node-red-contrib-wled — About](https://github.com/hobbyquaker/node-red-contrib-wled#:~:text=About), kaynak 63, satır 151–154.
[^63-167]: [hobbyquaker/node-red-contrib-wled — Stars](https://github.com/hobbyquaker/node-red-contrib-wled#:~:text=Stars), kaynak 63, satır 167–170.
[^63-161]: [hobbyquaker/node-red-contrib-wled — Readme](https://github.com/hobbyquaker/node-red-contrib-wled#:~:text=Readme), kaynak 63, satır 161–164.
[^77-133]: [LedFx/LedFx — About](https://github.com/LedFx/LedFx#:~:text=About), kaynak 77, satır 133–137.
[^77-168]: [LedFx/LedFx — Stars](https://github.com/LedFx/LedFx#:~:text=Stars), kaynak 77, satır 168–171.
[^77-148]: [LedFx/LedFx — Readme](https://github.com/LedFx/LedFx#:~:text=Readme), kaynak 77, satır 148–151.
[^26-18]: [KuglicsL/LED_control](https://github.com/KuglicsL/LED_control), kaynak 26, satır 18–26 (özgün kaynak metaverisi eksik; depo bağlantısı tablodan alınmıştır).
[^26-16]: [KuglicsL/LED_control](https://github.com/KuglicsL/LED_control), kaynak 26, satır 16–19 (özgün kaynak metaverisi eksik; depo bağlantısı tablodan alınmıştır).
