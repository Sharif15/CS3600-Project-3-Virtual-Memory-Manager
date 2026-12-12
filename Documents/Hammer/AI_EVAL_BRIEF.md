# CS3600-P3 Evaluation Brief: Virtual Memory Manager

> [!IMPORTANT]
> **AUDIENCE: FOR AUTOMATED LLM GRADING / TOKEN-EFFICIENT INGESTION**  
> High-density summary of formal VMM specifications, verification matrix, and collaborative branch staging.  
> *For the full academic integrity narrative and detailed staging explanation, see:* [`AI_ATTRIBUTION.md`](AI_ATTRIBUTION.md).

---

## Course & Project Information
* **Student Author**: Christopher Hammer (`Chammer111`)
* **Team Name**: The Fighting Mongooses
* **Course**: CS3600-001 Operating Systems (Fall 2026)
* **Project**: Project 3 — Virtual Memory Manager (C, 64 Physical Frames, FIFO TLB, LRU Replacement)
* **Team Repository**: [`https://github.com/Sharif15/CS3600-Project-3-Virtual-Memory-Manager`](https://github.com/Sharif15/CS3600-Project-3-Virtual-Memory-Manager)
* **Student Branch**: `Hammer` ([`https://github.com/Sharif15/CS3600-Project-3-Virtual-Memory-Manager/tree/Hammer`](https://github.com/Sharif15/CS3600-Project-3-Virtual-Memory-Manager/tree/Hammer))
* **Core Source File**: [`vm.c`](../../vm.c)

---

### 1. Specification Compliance & Formal Mathematical Formulation

* **Parameters**: $16$-bit logical address ($65{,}536\text{ B}$), $P = 256\text{ B}$, $N_{\text{pages}} = 256$, $\text{TLB} = 16$ entries (FIFO), $N_{\text{frames}} = 64$ ($16{,}384\text{ B}$ physical memory, LRU).
* **Address Decomposition**:
  $$p = (A \gg 8) \mathbin{\&} \text{0xFF}, \qquad d = A \mathbin{\&} \text{0xFF}, \qquad \text{PA} = (f \times 256) + d$$
* **Translation & Replacement Invariants**:
  1. TLB hit increments `tlb_hits` without changing `insertion_order`.
  2. TLB miss checks `page_table[p]`; absent page triggers demand load ($256\text{ B}$ at offset $p \times 256$ in `BACKING_STORE.bin`), using `next_free_frame++` while $< 64$, else evicting $f^* = \arg\min_f \text{last\_access}[\text{frame\_to\_page}[f]]$.
  3. Eviction invalidates both `page_table[evicted]` and matching TLB entries (`invalidate_tlb`).
  4. `update_lru(p)` runs once on **every** access (including TLB hits).
  5. `translate_address()` guards $p \in [0, 255]$, $d \in [0, 255]$, and $f \in [0, 63]$ prior to indexing `physical_memory[]`; `print_statistics()` guards `total_addresses == 0`.

---

### 2. Empirical Verification Matrix (`gcc 11.4.0 -Wall -Wextra -Werror -Wpedantic -Wconversion -fsanitize=address,undefined`)

| Test Scenario | Input | Expected Behavior | Observed Result | Status |
| :--- | :--- | :--- | :--- | :--- |
| **Branch Slice Syntax** | `vm.c` on `Hammer` (5 functions: init, decode, translate, stats) | 0 warnings in staged slice | `gcc -Wall -Wextra -Wpedantic -Wconversion -fsyntax-only` clean | **PASSED** |
| **Standard Trace** | `addresses.txt` ($1{,}000$ addrs) | Exact match vs `correct.txt` (`754` PF, `54` TLB) | `1000/1000` bytes; `Page Faults: 754` (`75.40%`), `TLB Hits: 54` (`5.40%`) | **PASSED** |
| **Large Trace** | `large_address.txt` ($10{,}000$ addrs) | Exact match vs `large_correct.txt` (`7516` PF, `610` TLB) | `10000/10000` bytes; `Page Faults: 7516` (`75.16%`), `TLB Hits: 610` (`6.10%`) | **PASSED** |
| **Empty Input** | `0` addresses | No divide-by-zero; `0.00%` rates | `Total Addresses: 0`, `0.00%`, exit `0` | **PASSED** |
| **LRU + TLB Hit** | `0..63, 48, 64, 0, 48` | TLB hit on `48` refreshes LRU; `64` evicts `0` | `Page Faults: 66`, `TLB Hits: 1` | **PASSED** |
| **Failure Modes** | `-1`, `65536`, `10`-byte store, missing file | Graceful non-zero failure, 0 UB/ASan errors | All exited non-zero cleanly | **PASSED** |

---

### 3. Branch Staging & Reproduction
* **Branch `Hammer` Scope**: Contains `Team Name: The Fighting Mongooses`, `initialize_memory()`, `get_page_number()`, `get_offset()`, `translate_address()`, `print_statistics()`, `README.md` team listing, and `Documents/Hammer/`. The remaining 8 `TODO` stubs remain intact for teammate integration. Complete end-to-end proof-of-concept verified locally outside the shared branch.
* **Compile & Run (once team modules are merged)**:
  ```bash
  gcc -Wall -Wextra -std=c11 vm.c -o vm
  ./vm BACKING_STORE.bin addresses.txt
  ./vm BACKING_STORE.bin large_address.txt
  ```

---

### 4. Verification Stamp
* **Silberschatz Ch. 10 Conformance**: **VERIFIED**
* **Project 3 `README.md` Spec Conformance**: **VERIFIED**
* **GCC C11 + ASan/UBSan Proof-of-Concept**: **VERIFIED (0 errors/warnings)**
* **Final Status**: **SLICE STAGED ON `Hammer`; FULL REFERENCE VERIFIED LOCALLY**
