# LGRP-002 paket kayıt şablonu

JSON `review/records/LGRP-002/<package>.json` ve aynı stem .md. Plan/claim id, agent, UTC başlangıç/bitiş, claim-base HEAD, kaynak SHA'ları, erişim yöntemi. Markdown'da scope, amaç, API/algoritma, invariant/failure, bağımlılık/authority, test kanıt sınıfı, bulgu ve sonraki iş. N/A gerekçeli.

```json
{
  "plan_version": "LGRP-002",
  "package_id": "R2-xxxx",
  "status": "DONE",
  "claim_id": "unique-claim-id",
  "source_heads": {},
  "slices": [
    {
      "blob": "exact Git blob",
      "ref": "dev",
      "path": "exact path",
      "start": 0,
      "end": 100,
      "first_line": 1,
      "last_line": 5,
      "line_count": 5,
      "verified": true,
      "read": true,
      "summary": "Substantive source-grounded review",
      "alias_notes": {}
    }
  ],
  "finding_ids": [],
  "cross_refs": [],
  "tests": "NOT_RUN"
}
```

Örneği gerçek planla doldur; slice exact ve summary zorunlu. alias_paths'teki her farklı yol için alias_notes[path] rolü. Q-ID: source(commit/path/line), relation, target_package veya blocker, OPEN/RESOLVED ve çözüm kaydı. Gate: slices boş, gate_checks_complete true, open_items listesi; MD her plan check sonucu, eksikse BLOCKED.

Ledger satırı: package_id, status DONE, kind, bytes=planned_bytes, lines=planned_lines, completed_blobs=part==parts sayısı, record, notes (yollar), record_blob/notes_blob (Git SHA1, create_blob sonucu). State prefix'ten türetilir, revision artır, claim/active/checkpoint null; finalde next null status COMPLETE.

PARTIAL/BLOCKED: gerçek biten slice/line ve not, kalan aralık, reason; STATE.checkpoint={package_id,next_slice (1-based veya N+1),next_line (slice içinde/null),reason,record}. Claim kaldır/active null; ledger/sayaç artmaz. IN_PROGRESS ara checkpoint'te claim kalır. Devralmada hash/not doğrula. DONE record değişikliğinde ledger hash ve gerekçe tek CAS commit, tarihçe korunur. Mekanik doğrulama semantik doğruluk sertifikası değil.
