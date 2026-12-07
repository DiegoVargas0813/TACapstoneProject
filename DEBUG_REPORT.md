# Error reproduction 

## Passing Test
```bash
python3 week11/day01/test_acceptance.py \
  build/gateway gateway/schema.sql --scenario normal
```

**Result:**
```bash
PASS normal: ISO responses, routing and persistence
```

## Failing Test
```bash
python3 week11/day01/test_acceptance.py \
  build/gateway gateway/schema.sql --scenario local
```
**Result:**

```bash
Traceback (most recent call last):
  File "/workspace/week11/TACapstoneProject/week11/day01/test_acceptance.py", line 174, in <module>
    main()
  File "/workspace/week11/TACapstoneProject/week11/day01/test_acceptance.py", line 156, in main
    assert actual_rows == expected_rows, (
           ^^^^^^^^^^^^^^^^^^^^^^^^^^^^
AssertionError: SQLite mismatch:
expected=[('005001', 'DECLINED', '61'), ('005002', 'DECLINED', '14'), ('005003', 'DECLINED', '03')]
actual=[('005001', 'PENDING', None), ('005002', 'PENDING', None), ('005003', 'PENDING', None)]
```

## Symptoms
Transactions with STAN numbers 005001,005002 and 005003 have a status of PENDING instead of DECLINED and are missing a reason code in the database.

## Hypothesis
The logic to update the tables after running local checks that lead to a rejection is not updating the tables.

# GDB Debugging


## Session::record_transaction
Based on the initial assumption, the ```record_transaction()``` function was set as a breakpoint.


```bash
(gdb) break payment_gateway::Session::record_transaction
Breakpoint 1 at 0x1efeb: file /workspace/week11/TACapstoneProject/gateway/src/session.cpp, line 56.
(gdb) run
Starting program: /workspace/week11/TACapstoneProject/build/gateway 127.0.0.1:8500 127.0.0.1:8501
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/lib/x86_64-linux-gnu/libthread_db.so.1".
[gateway] Listening on 127.0.0.1:8500
[New Thread 0x7ffff795c6c0 (LWP 40460)]
[Switching to Thread 0x7ffff795c6c0 (LWP 40460)]

Thread 2 "gateway" hit Breakpoint 1, payment_gateway::Session::record_transaction (this=0x7ffff0000cd0, msg=..., direction=0x555555587ac8 "request")
    at /workspace/week11/TACapstoneProject/gateway/src/session.cpp:56
56          if(!database_)return;
```

Then the current contents of our parsed message where inspected.

```bash
 info args
this = 0x7ffff0000cd0
msg = @0x7ffff7957d80: {mti = "0100", present = {_M_elems = {false, false, true, false, true, false, false, false, false, false, false, true, false, true, false <repeats 23 times>, true, 
      false, false, false, false, true, false <repeats 86 times>}}, fields = {_M_elems = {"", "", "4", '1' <repeats 15 times>, "", "000001000000", "", "", "", "", "", "", "005001", "", "1207", 
      "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "000000005001", "", "", "", "", "MERCHANT0000001", "", "", "", "", "", "", "", "", "", "", "", 
      "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", 
      "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", ""}}}
direction = 0x555555587ac8 "request"
```

To this point everything looks good. 

Then, we finished the exection of record_transaction and go back to where it was called.
```bash
(gdb) finish
Run till exit from #0  payment_gateway::Session::record_transaction (this=0x7ffff0000cd0, msg=..., direction=0x555555587ac8 "request")
    at /workspace/week11/TACapstoneProject/gateway/src/session.cpp:56
payment_gateway::Session::start (this=0x7ffff0000cd0) at /workspace/week11/TACapstoneProject/gateway/src/session.cpp:303
303                         record_transaction(response,"request");
(gdb) list
298                 if(!reason.empty()) {
299                     const auto response=make_decline(request,reason);
300                     std::string output=framed(parser.compose(response));
301                     try {
302                         record_transaction(request,"request");
303                         record_transaction(response,"request");
304                     } catch(const std::exception& e) {
305                         log(std::string("Decline persistence error: ")+e.what());
306                     }
307                     if(!write_exact(client_.native_handle(),output,client_timeout))break;
(gdb) 
```

Here we notice something odd. Lines 302 and 303 of session.cpp use the same direction.
```
record_transaction(request,"request");
record_transaction(response,"request");
```

We reach the ```record_transaction()``` execution in line 303 and we extract the following information.
```bash
(gdb) print msg.mti
$1 = "0110"
(gdb) print direction
$2 = 0x555555587ac8 "request"
(gdb) print msg.fields[11]
$3 = "005001"
(gdb) print msg.fields[39]
$4 = "61"
(gdb) list 55,74
```

The MTI and fields act like a response but it has a direction of request.

Checking ```record_transaaction()``` more in deptch we noticed the following.
```
(gdb) print is_request
$5 = true
(gdb) print operation
$6 = 0x0
(gdb) next
118     }
```

# The root cause
We can now determine the source of the error. The line 303 in session.cpp should set the direction to response, otherwise the loop inside ```record_transactio()``` is unable to match the operation which leads to an early return of the function. Thus never executing the logic to update the DB.


# Final Test
```bash
Test project /workspace/week11/TACapstoneProject/build
    Start 1: parser_complete
1/1 Test #1: parser_complete ..................   Passed    0.01 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.02 sec
root@cf82e9da55ce:/workspace/week11/TACapstoneProject# 
root@cf82e9da55ce:/workspace/week11/TACapstoneProject# python3 week11/day01/test_acceptance.py \
build/gateway gateway/schema.sql --scenario normal
PASS normal: ISO responses, routing and persistence
root@cf82e9da55ce:/workspace/week11/TACapstoneProject# python3 week11/day01/test_acceptance.py   build/gateway gateway/schema.sql --scenario local
PASS local: ISO responses, routing and persistence
```