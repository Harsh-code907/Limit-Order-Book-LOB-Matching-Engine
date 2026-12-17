# FIFO Limit Order Book

A standalone C++14 price-time-priority matching engine with limit and market orders,
cancellation, CSV replay, and a synthetic event benchmark.
Best bid, ask, and spread values use libstdc++'s C++14 experimental optional.

## Build and test

```powershell
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

With MinGW GCC 6.3, run these PowerShell commands from the project root:

```powershell
g++ -std=c++14 -I include src\main.cpp src\order_book.cpp -o lob_cli.exe
g++ -std=c++14 -UNDEBUG -I include src\order_book.cpp tests\test_order_book.cpp -o test_order_book.exe
.\test_order_book.exe
```

## CLI

Replay CSV events:

```text
lob_cli --replay orders.csv
```

The CSV columns are `timestamp,action,order_id,side,type,price,quantity`.
Use `NEW` with `BUY` or `SELL` and `LIMIT` or `MARKET`; `CANCEL` uses
`order_id` and ignores the remaining fields. Market orders do not rest and
ignore `price`. The header row is optional.

Run the deterministic synthetic benchmark (100,000 events by default):

```text
lob_cli --benchmark [event-count]
```

Cancellation marks an order inactive in its deque node and removes its
id-to-location entry in average O(1); inactive nodes are lazily discarded
when they reach the front of a price level. This preserves FIFO order without
scanning a level on cancellation.
