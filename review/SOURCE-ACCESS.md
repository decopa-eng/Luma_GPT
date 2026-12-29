# Sabit kaynak erişimi

Upstream [decopa-eng/Luma](https://github.com/decopa-eng/Luma), exact commit'ler [index](index/INDEX.json). ZIP'ler bu depoya kopyalanmadı. ZIP CRC/comment + full Git blob hash. Git worktree erişimi varsa okuyucu `git rev-parse <commit>:<path>` ve `git cat-file blob <sha>` kullanır, değişmiş working tree'ye güvenmez. Plain frozen checkout için full file hash. Connector için sabit commit ve tam UTF-8 dosya/blob base64; byte/hash doğrula. Büyük blob limitine takılırsa exact ZIP/checkout iste veya BLOCKED; line range tek başına full blob hash değildir. Bu ortam git ls-remote DNS hatası verdi; connector ve ZIP erişilebilir.

Örnek: `python tools/read_review_slice.py --workspace . --shard review/plan-v2/R2-0001-R2-0012.json --package R2-0001 --slice 1 --source /path/to/Luma-docs-wp01-execution-readiness.zip`. Okuyucu mekanik doğrulama, semantik analiz ajan sorumluluğu. Sır/kişisel cihaz yedeği/ham PCM yükleme.
