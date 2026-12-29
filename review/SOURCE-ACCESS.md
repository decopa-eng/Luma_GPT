# Sabit kaynak erişimi — Luma_GPT baseline

[Manifest](baseline/manifest.json), [doğrulanmış kapsam](baseline/SCOPE.json), [P02 evidence](preparation/rounds/P02.md). Öncelikli kaynak `decopa-eng/Luma_GPT`, sabit import commit `bb2d661833d1017ec67851d3490223ba887fccfc`, `sources/LB-2026-12-29-01/{dev,main,validation}/<upstream-path>`. Upstream commit yalnız provenance/delta. Üç ağaç immutable; kaynak kodu yürütülmez.

Yerel Luma_GPT Git checkout (shallow ise aynı repo import commit fetch):
```sh
git fetch --no-tags --depth=1 origin bb2d661833d1017ec67851d3490223ba887fccfc
python3 tools/read_review_slice.py --workspace . --shard review/plan-v2/R2-0001-R2-0012.json --package R2-0001 --slice 1
```
Örnek provisional plan içindir; P10 öncesi yalnız hazırlık mekanik doğrulama. Aktif plan shard'ını STATE'den al. Default frozen-git: manifest/index binding, exact import commit/path/blob ve full SHA1/size/UTF-8/line interval; dirty working tree kullanılmaz. Legacy ZIP veya upstream checkout: explicit `--source-format legacy-upstream --source <path>` (source identity ve hash doğrulanır). Connector: sabit Luma_GPT import commit/path veya blob; full byte hash doğrulanmadan source verified deme. Büyük blob limitinde Git checkout veya ücretsiz runner ile exact doğrulanmış bounded output. P02 CLI gerçek AGENTS.md L1-17 metadata PASS; 769 provisional aralık full source ile PASS. Source reading semantik inceleme değildir. Orijinal ZIP container yüklenmedi, exact açılmış kaynak ağaçları saklandı.
