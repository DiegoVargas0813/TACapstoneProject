# RB-01 — Card Expiration Validation

## Overview

This project extends the existing ISO 8583 payment gateway with card expiration validation according to the RB-01 business specification.

Applicable requests containing DE14 are validated before forwarding:

- **DE39 = 54:** Expired card.
- **DE39 = 30:** Missing or invalid date information.
- **Valid expiration:** Continue normal transaction processing.

Responses, reversals, advice messages, and requests without DE14 retain their existing behavior.

## Requirements

- C++17
- CMake
- Boost headers
- SQLite3 development libraries
- Python 3

## Build

From the project root, execute:

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build -j2
```

## Run Unit Tests

Execute the following command to display individual test results:

```bash
./build/test_rb01
```

Alternatively, run the tests through CTest:

```bash
ctest --test-dir build --output-on-failure
```

### Test Results

```text
Total tests: 28
Passed: 28
Failed: 0
```

The unit tests cover valid and expired cards, expiration boundaries, invalid dates, leap years, missing fields, applicable transaction types, and exempt messages.

## Run Local Decline Integration Test

Initialize the database:

```bash
python3 tools/init_database.py --db gateway.sqlite
```

Start the gateway:

```bash
ISO8583_DB_PATH="$PWD/gateway.sqlite" \
./build/gateway 127.0.0.1:8500 127.0.0.1:8501
```

In a separate terminal, execute:

```bash
python3 tests/test_gateway_rb01.py
```

The gateway should return an `0110` response with DE39 set to `54`. No running upstream authorizer is required for this local rejection test.

## Version Control

- Baseline tag: `baseline`
- Implementation branch: `ExpiryDateCheck`

The existing parser, database schema, transport architecture, and unrelated business rules remain unchanged.