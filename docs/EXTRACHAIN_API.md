# ExtraChain Console API

REST API for interacting with the ExtraChain node.

**Base URL:** `http://<host>:17581`  
**Authentication:** All endpoints require an `token` parameter (POST body or query string).

Contract endpoints accept an `arguments` JSON value or MessagePack bytes in the URL-safe Base64
`arguments_base64` field. State-changing calls return `202` with a transaction hash. Read-only
queries return the contract result without creating a transaction.

Under Shadow finality the committee gives the final transaction another hash. Then the response of
a state-changing contract or migration request also has `intent_hash`. `/transaction/send` returns
the intent hash in `hash`, with `intent` set to `true`, also for a contract token. Use it in
`GET /transaction/intent?hash=<intent hash>&token=<api token>` to read the status of the request:
`Finalized`, `Rejected` (the request failed and used its nonce) or `Expired`.

Contract calls use transaction schema `2`. Each call records the previous and result state hash.
Deploy, upgrade, and every 256th state change publish an ExDFS checkpoint. Other calls update one
local atomic state head and do not create a state file or manifest.

| Method | Path | Purpose |
|---|---|---|
| `POST` | `/contract/deploy` | Deploy a WebAssembly contract |
| `POST` | `/contract/call` | Submit a state-changing contract method |
| `POST` | `/contract/query` | Run a read-only contract method |
| `GET` | `/contract/inspect` | Read the active version and state hashes |
| `POST` | `/contract/upgrade` | Submit an owner-approved immutable module upgrade |

Legacy token migration uses separate operations. Core does not create and link a target contract
in one request.

| Method | Path | Purpose |
|---|---|---|
| `POST` | `/token/migration/publish-target` | Publish an inactive standard token contract |
| `POST` | `/token/migration/link` | Link a legacy token to its confirmed target contract |
| `GET` | `/token/migration/status` | Read migration progress and errors |

The publish request requires `token_id`, `token`, and an optional `language`. It returns the deploy
transaction hash and `target_contract_id`. Wait until this deployment is confirmed. Then send
`token_id`, `target_contract_id`, and `token` to the link endpoint. The status endpoint accepts the
API token as a query parameter.

To start the API, pass `--api-token` on launch:
```bash
./extrachain-console --api-token <your_token>
```

**Requirements:** The `/mint` endpoint requires a `minting_actor.json` file placed next to the binary:
```json
["<owner_actor_id>", 1, "<public_key_base64>", "<secret_key_base64>"]
```
If the file is missing, `/mint` will return `500 failed to open minting_actor.json`.

**Error format:** All error responses use the following JSON structure:
```json
{
  "error": "error message"
}
```

---

## Endpoints

### POST /balance

Returns the ROCC token balance for a given actor.

**Body:**
```json
{
  "actor_id": "<actor id>",
  "token": "<api token>"
}
```

**Response (200):**
```json
{
  "actor_id": "769cfeb282cd66f46cbb02d22e5e482e98ea92d8",
  "balance": "160"
}
```

**Errors:**
| Code | Reason |
|------|--------|
| 400 | `actor_id required` / `invalid actor_id` / `token is not valid` |
| 404 | `actor not found` |

**Example:**
```bash
curl -X POST http://<host>:17581/balance \
  -H "Content-Type: application/json" \
  -d '{"actor_id": "769cfeb282cd66f46cbb02d22e5e482e98ea92d8", "token": "<api_token>"}'
```

---

### POST /mint

Mints ROCC tokens to a specified actor. Owner-signed, no balance required.

**Limits:** `amount` must be between 0 and 5000 per request.

**Body:**
```json
{
  "actor_id": "<receiver actor id>",
  "amount": "<amount>",
  "token": "<api token>"
}
```

**Response (200):**
```json
{
  "hash": "ecd5618e1929fd0076b53125d39d4cf90ea9133d9405ceeef53b294992bcd1b1",
  "receiver": "769cfeb282cd66f46cbb02d22e5e482e98ea92d8",
  "amount": "10"
}
```

**Errors:**
| Code | Reason |
|------|--------|
| 400 | `actor_id required` / `amount required` / `token is not valid` |
| 400 | `invalid actor_id` / `invalid amount` / `amount must be positive` |
| 400 | `amount exceeds maximum of 5000` |
| 404 | `actor not found` |
| 500 | `transaction failed: <reason>` |

**Example:**
```bash
curl -X POST http://<host>:17581/mint \
  -H "Content-Type: application/json" \
  -d '{"actor_id": "769cfeb282cd66f46cbb02d22e5e482e98ea92d8", "amount": "100", "token": "<api_token>"}'
```

---

### GET /get_actor

Returns the public key of an actor by ID. Can be used to check if an actor exists in the network.

**Query parameters:**
| Parameter | Required | Description |
|-----------|----------|-------------|
| `id` | yes | Actor ID |
| `token` | yes | API token |

**Response (200):**
```json
{
  "public_key": "bkviwxUKHRoLr-XxGuH7TJqixDRho1RVOZwBvO1_x34"
}
```

**Errors:**
| Code | Reason |
|------|--------|
| 400 | `id required` / `invalid actor_id` / `token is not valid` |
| 400 | `No actor` — actor not registered in the network |

**Example:**
```bash
curl "http://<host>:17581/get_actor?id=aa8d056f1165e5455400be99989e33edbeb9c090&token=<api_token>"
```

---

### GET /verify_actor

Verifies a Ed25519 signature against an actor's public key.

**Query parameters:**
| Parameter | Required | Description |
|-----------|----------|-------------|
| `id` | yes | Actor ID |
| `signature` | yes | Base64-encoded signature |
| `token` | yes | API token |

**Response (200):**
```json
{
  "result": true
}
```

**Errors:**
| Code | Reason |
|------|--------|
| 400 | `id required` / `signature required` / `token is not valid` |
| 400 | `invalid actor_id` / `No actor` |
| 400 | `Base64 decoding failed` / `Invalid signature length` / `verification failed` |

**Example:**
```bash
curl "http://<host>:17581/verify_actor?id=aa8d056f1165e5455400be99989e33edbeb9c090&signature=<base64_sig>&token=<api_token>"
```

---

### GET /count_sections

Returns the current section count of the DAG.

**Query parameters:**
| Parameter | Required | Description |
|-----------|----------|-------------|
| `token` | yes | API token |

**Response (200):**
```json
{
  "count_sections": "1042"
}
```

**Example:**
```bash
curl "http://<host>:17581/count_sections?token=<api_token>"
```

---

### GET /count_transactions_in_section

Returns the number of transactions in a given section.

**Query parameters:**
| Parameter | Required | Description |
|-----------|----------|-------------|
| `number_section` | yes | Section number |
| `token` | yes | API token |

**Response (200):**
```json
{
  "section_number": "42",
  "count_transactions": 7
}
```

**Errors:**
| Code | Reason |
|------|--------|
| 400 | `number_section required` / `invalid number section` / `token is not valid` |

**Example:**
```bash
curl "http://<host>:17581/count_transactions_in_section?number_section=42&token=<api_token>"
```

---

### POST /transaction_by_hash_and_section_id

Returns transaction details by hash and section ID.

**Body:**
```json
{
  "hash": "<transaction hash>",
  "section_id": 42,
  "token": "<api token>"
}
```

**Response (200):**
```json
{
  "hash": "ecd5618e...",
  "sender": "46710a2d823c23db9fc2ac01e0f84212a8128373",
  "receiver": "769cfeb282cd66f46cbb02d22e5e482e98ea92d8",
  "amount": "10",
  "date": "02/04/2026",
  "time": "14:32:11",
  "type": "minting"
}
```

**Transaction types:**

| Value | Type |
|-------|------|
| `genesis` | Genesis |
| `regular` | Regular transfer |
| `repeatable` | Repeatable transfer |
| `init_contract` | Contract initialization |
| `reward` | Mining reward |
| `burn` | Token burn |
| `conversion` | Token conversion |
| `minting` | Token minting |
| `balance` | Balance snapshot |

**Errors:**
| Code | Reason |
|------|--------|
| 400 | `hash required` / `section_id required` / `token is not valid` |
| 400 | `section not found` / `list transactions is empty` / `transaction not found` |

**Example:**
```bash
curl -X POST http://<host>:17581/transaction_by_hash_and_section_id \
  -H "Content-Type: application/json" \
  -d '{"hash": "ecd5618e...", "section_id": 42, "token": "<api_token>"}'
```

---

### POST /have_rewards

Checks whether an actor has received mining rewards within a given time period.

**Body:**
```json
{
  "actor_id": "<actor id>",
  "period": "1d",
  "token": "<api token>"
}
```

**Period format:** `Xd Xh Xm Xs` (e.g. `1d`, `12h`, `30m`, `1d12h`). Defaults to `1d` if omitted.

**Response (200):**
```json
{
  "actor_id": "769cfeb282cd66f46cbb02d22e5e482e98ea92d8",
  "has_rewards": true,
  "reward_count": 3,
  "period_ms": 86400000,
  "period_str": "1d"
}
```

**Errors:**
| Code | Reason |
|------|--------|
| 400 | `actor_id required` / `invalid actor_id` / `token is not valid` |

**Example:**
```bash
curl -X POST http://<host>:17581/have_rewards \
  -H "Content-Type: application/json" \
  -d '{"actor_id": "769cfeb282cd66f46cbb02d22e5e482e98ea92d8", "period": "12h", "token": "<api_token>"}'
```

---

### POST /subscription_state

Checks whether an actor has an active Raccoon subscription.

**Body:**
```json
{
  "actor_id": "<actor id>",
  "token": "<api token>"
}
```

**Response (200):**
```json
{
  "actor_id": "769cfeb282cd66f46cbb02d22e5e482e98ea92d8",
  "active": true,
  "subscribed": false
}
```

**Fields:**
- `active` — subscription feature is active on the network
- `subscribed` — this actor has an active subscription

**Errors:**
| Code | Reason |
|------|--------|
| 400 | `actor_id required` / `invalid actor_id` / `token is not valid` |
| 400 | `can not find subscription` |

**Example:**
```bash
curl -X POST http://<host>:17581/subscription_state \
  -H "Content-Type: application/json" \
  -d '{"actor_id": "769cfeb282cd66f46cbb02d22e5e482e98ea92d8", "token": "<api_token>"}'
```

---

### Stake: POST /stake/deposit, POST /stake/exit, GET /stake/status

The system account of the node enters or leaves the consensus participants by its own signed
requests. No other account gives a permission. The interactive console has the same commands:
`stake deposit <amount>`, `stake exit`, and `stake status`. The rules are in `docs/OPERATOR_GUIDE.md`
of ExtraChain Core.

| Method | Path | Body or query | Result |
|---|---|---|---|
| `POST` | `/stake/deposit` | `{"amount": "<ExC, at most 8 decimals>", "token": "<api token>"}` | `{"intent": "<intent hash>"}` |
| `POST` | `/stake/exit` | `{"token": "<api token>"}` | `{"intent": "<intent hash>"}` |
| `GET` | `/stake/status` | `?token=<api token>` | The stake in the final state |

The first deposit makes the vote and VRF keys of the node. Read the request status with
`GET /transaction/intent?hash=<intent hash>&token=<api token>`. A deposit gives weight two or three
epochs later. After an exit, the stake goes back after the evidence period.

**Status response (200):**
```json
{
  "validator_id": "<validator id>",
  "units": 2500000000,
  "release_time": 0,
  "penalized": false,
  "storage_units": 4,
  "proven_units": 4,
  "coins": 25,
  "weight": 4,
  "epoch": 31
}
```

**Fields:**
- `units` — the stake in base units (10^-8 ExC)
- `release_time` — zero while the stake is active; after an exit or a penalty, the block time when the stake goes back
- `penalized` — a penalty for a double vote removed a part of the stake
- `storage_units`, `proven_units` — the declared packed units, and the units that the checks accept
- `coins` — the whole ExC that take part; zero after an exit or a penalty, or below the minimum stake
- `weight`, `epoch` — the weight in the next set that the final state gives; zero means that the node does not vote in that epoch

**Errors:**
| Code | Reason |
|------|--------|
| 400 | `invalid json` / `amount required` / `token is not valid` |
| 404 | `no stake` (status only) |
| 409 | `Shadow finality is not active` |
| 409 | The name of the consensus error that refused the request, for example `NotReady` before the node has a final state |

**Example:**
```bash
curl -X POST http://<host>:17581/stake/deposit \
  -H "Content-Type: application/json" \
  -d '{"amount": "25", "token": "<api_token>"}'
curl "http://<host>:17581/stake/status?token=<api_token>"
```
