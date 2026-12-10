# ISO 8583 Gateway – Merchant Transaction Permissions

## Overview

This project extends the existing ISO 8583 payment gateway with merchant transaction permission validation.

The gateway checks the `merchant_permissions` table using a transaction identifier composed of the MTI and the first two characters of DE3.

Permitted transactions continue to the authorizer, while unauthorized transaction types are rejected locally with response code `58`. Permission changes take effect without recompiling or restarting the gateway.

## Dependencies

```bash
sudo apt-get install cmake g++ libboost-dev libsqlite3-dev python3 sqlite3
```

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j2
```

## Database initialization

```bash
python3 tools/init_database.py --db payments.sqlite
```

This initializes the required tables and initial merchant permissions while preserving existing transaction records.

## Running the gateway

### Terminal 1 – Authorizer

```bash
python3 tools/lab_peer.py authorizer --port 8501
```

### Terminal 2 – Gateway

```bash
ISO8583_DB_PATH="$PWD/payments.sqlite" \
./build/gateway 127.0.0.1:8500 127.0.0.1:8501
```

### Terminal 3 – Client

Run the following commands to test merchant permission validation.

**Permitted transaction – Expected DE39=00**

```bash
python3 tools/lab_peer.py client --mti 0200 --de3 4F0000 --merchant MERCHANT0000001
```

**Transaction without permission – Expected DE39=58**

```bash
python3 tools/lab_peer.py client --mti 0200 --de3 4F0000 --merchant MERCHANT0000003
```

**Another permitted transaction type – Expected DE39=00**

```bash
python3 tools/lab_peer.py client --mti 0200 --de3 200000 --merchant MERCHANT0000001
```

## Live permission changes

With the gateway running, remove a merchant's permission:

```bash
sqlite3 payments.sqlite "DELETE FROM merchant_permissions WHERE merchant_ref='MERCHANT0000001' AND transaction_type='02004F';"
```

Repeat the first permitted transaction test. The expected response is now `58`.

Restore the permission:

```bash
sqlite3 payments.sqlite "INSERT OR IGNORE INTO merchant_permissions VALUES ('MERCHANT0000001', '02004F');"
```

Repeat the transaction. The expected response is `00`.

## Database verification

View merchant permissions:

```bash
sqlite3 -header -column payments.sqlite "SELECT * FROM merchant_permissions;"
```

View transaction outcomes:

```bash
sqlite3 -header -column payments.sqlite "SELECT stan, merchant_ref, operation, status, outcome_code FROM transactions;"
```

## Automated tests

```bash
ctest --test-dir build --output-on-failure
```

## Implementation scope

- Merchant permission validation for `0100` and `0200` requests.
- Local rejection with response code `58`.
- Dynamic permission lookup using SQLite.
- Preservation of existing validations and transaction records.
- Existing advice, reversal and network management flows remain unchanged.