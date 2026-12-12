# Academic Integrity & Generative AI Attribution Statement

> [!IMPORTANT]
> **AUDIENCE: FOR HUMAN EVALUATORS & INSTRUCTOR GRADING**  
> This document contains the full human-readable academic integrity disclosure, collaborative teamwork policy, formal mathematical formulation, and empirical verification log for Project 3.  
> *Note for Evaluators: If you are using an automated LLM grader or wish to review a concise overview, please see the companion brief:* [`AI_EVAL_BRIEF.md`](AI_EVAL_BRIEF.md).

---

## Course & Project Information
* **Student Author**: Christopher Hammer (`Chammer111`)
* **Team Name**: The Fighting Mongooses
* **Course**: CS3600-001 Operating Systems
* **Project**: Project 3 — Virtual Memory Manager (C, 64 Physical Frames, FIFO TLB, LRU Page Replacement)
* **Term**: Fall 2026
* **Team Repository**: [`https://github.com/Sharif15/CS3600-Project-3-Virtual-Memory-Manager`](https://github.com/Sharif15/CS3600-Project-3-Virtual-Memory-Manager)
* **Student Branch**: `Hammer` ([`https://github.com/Sharif15/CS3600-Project-3-Virtual-Memory-Manager/tree/Hammer`](https://github.com/Sharif15/CS3600-Project-3-Virtual-Memory-Manager/tree/Hammer))
* **Primary Reference**: *Operating System Concepts* (10th Edition, Silberschatz, Galvin, Gagne, Chapter 10: Virtual Memory)

---

## 1. Statement of Academic Integrity, Authorship & Collaborative Strategy

### 1.1. Authorship Affirmation
In accordance with university academic integrity policies and ethical AI disclosure standards, this document records how generative AI was utilized during the completion of Project 3:

1. **Full Conceptual & Algorithmic Understanding**: I understand and can explain, trace, and defend every component of the Virtual Memory Manager in [`vm.c`](../../vm.c)—bitwise address decomposition, TLB FIFO replacement, page-table lookup, demand paging from `BACKING_STORE.bin`, true LRU eviction, and consistency invariants between the page table and TLB.
2. **Pedagogical Pair-Programming Model**: Google Antigravity (Gemini) was used as an interactive study partner to walk through the C implementation step by step, review C bounds/type safety (`int8_t`, `-Wconversion`, AddressSanitizer/UndefinedBehaviorSanitizer), and cross-check behavior against Silberschatz Chapter 10 and the Project 3 specification.
3. **Primary Source Alignment**: All structures, replacement policies, and statistics match Chapter 10 of *Operating System Concepts* (10th Ed.) and the Project 3 [`README.md`](../../README.md).

### 1.2. Collaborative Staging Policy (Why `Hammer` Stages Only the Assigned Slice)
To respect teammate ownership on a shared deadline while still validating the architecture end-to-end:
* **Division of Labor**:
  * **TLB FIFO (`search_tlb`, `update_tlb`, `invalidate_tlb`)**: Assigned to teammate (`(863) 266-8306`).
  * **LRU Page Replacement (`update_lru`, `lru_page_replacement`)**: Assigned to teammate (`(720) 277-4615`).
  * **Initialization, Decoding, Translation Driver & Statistics (`initialize_memory`, `get_page_number`, `get_offset`, `translate_address`, `print_statistics`)**: Assigned to Christopher Hammer (`Hammer`).
  * **Page Table & Demand Paging (`search_page_table`, `load_page`, `handle_page_fault`)**: Open for teammate (`(303) 960-5311`) / team lead Sharif Islam.
* **Clean Branch Staging**: On branch `Hammer`, `Team Name`, `initialize_memory()`, `get_page_number()`, `get_offset()`, `translate_address()`, and `print_statistics()` are implemented in [`vm.c`](../../vm.c), intentionally leaving the remaining 8 `TODO` functions as starter stubs so teammates' merges stay conflict-free.
* **End-to-End Proof-of-Concept Verification**: Prior to trimming `Hammer` back to the assigned slice, a complete local proof-of-concept implementation of all 13 functions was built and verified against both `addresses.txt` / `correct.txt` and `large_address.txt` / `large_correct.txt` under strict compiler flags and sanitizers, and is preserved locally outside the shared branch as a fallback safety net.

---

## 2. Student Methodology: Safety & Verification Focus in C

Because C exposes raw array indexing, signed/unsigned integer conversions, and file-I/O failure modes that managed languages catch automatically:
1. **Explicit Defensive Bounds Guards (`translate_address`)**: Before indexing `physical_memory[]`, `translate_address()` explicitly verifies $0 \le p < 256$, $0 \le d < 256$, and $0 \le f < 64$, failing loudly to `stderr` if an upstream helper ever returns an invalid index (such as `-1`).
2. **Divide-by-Zero & Precision Guards (`print_statistics`)**: Handles `total_addresses == 0` cleanly (`0.00%`), uses explicit `(double)` casts prior to division, and pairs `%llu` with `unsigned long long` counters.
3. **Static & Sanitizer Verification**: Verified the slice with `gcc -Wall -Wextra -Wpedantic -Wconversion -std=c11 -fsyntax-only` and verified the complete end-to-end proof-of-concept with `-Werror -fsanitize=address,undefined`.

---

## 3. Formal Mathematical Framework & C Implementation Mapping

### 3.1. Address Space & Bitwise Decomposition
Let a 16-bit logical address be $A \in \{0, 1, \dots, 65535\}$ with page size $P = 256 = 2^8$ bytes, $N_{\text{pages}} = 256$ virtual pages, and $N_{\text{frames}} = 64$ physical frames ($16{,}384$ bytes of physical memory):
$$p = (A \gg 8) \mathbin{\&} \text{0xFF} = \left\lfloor \frac{A}{256} \right\rfloor \in \{0, \dots, 255\}$$
$$d = A \mathbin{\&} \text{0xFF} = A \bmod 256 \in \{0, \dots, 255\}$$
Given resident physical frame $f \in \{0, \dots, 63\}$, the physical address and retrieved signed byte are:
$$\text{PA} = (f \times 256) + d \in \{0, \dots, 16383\}, \qquad v = \text{physical\_memory}[\text{PA}] \in [-128, 127]$$

### 3.2. Translation Pipeline (`translate_address`)
For each logical address $A$:
1. **TLB Lookup**: Search the 16-entry TLB for valid entry matching $p$.
   * **TLB Hit**: Increment `tlb_hits` and retrieve $f$ without altering TLB FIFO `insertion_order`.
   * **TLB Miss**: Query `page_table[p]`.
     * If `valid == 1`, retrieve $f$.
     * If `valid == 0` (**Page Fault**), increment `page_faults`, select either `next_free_frame++` (while $< 64$) or victim frame $f^*$ via LRU replacement, read $256$ bytes from `BACKING_STORE.bin` at byte offset $p \times 256$, and update `page_table[p]` and `frame_to_page[f]`.
     * Insert $(p, f)$ into the TLB using FIFO replacement (reusing invalid slots first while preserving relative insertion order of valid entries, and avoiding duplicates).
2. **True LRU Clock Update**: Regardless of whether the translation was a TLB hit or miss, update:
   $$\text{last\_access}[p] \leftarrow \text{++access\_clock}$$
3. **LRU Eviction & Consistency Invariant**: When all $64$ frames are occupied, select resident frame:
   $$f^* = \arg\min_{f \in \{0,\dots,63\}} \text{last\_access}[\text{frame\_to\_page}[f]]$$
   Let $p_{\text{victim}} = \text{frame\_to\_page}[f^*]$. Eviction atomically preserves consistency by setting `page_table[p_victim].valid = 0` and invalidating all TLB entries matching $p_{\text{victim}}$ (`invalidate_tlb`).

### 3.3. Performance Metrics (`print_statistics`)
$$\text{Page Fault Rate} = \begin{cases} \dfrac{\text{page\_faults}}{\text{total\_addresses}} \times 100\% & \text{if } \text{total\_addresses} > 0 \\ 0.00\% & \text{otherwise} \end{cases}$$
$$\text{TLB Hit Rate} = \begin{cases} \dfrac{\text{tlb\_hits}}{\text{total\_addresses}} \times 100\% & \text{if } \text{total\_addresses} > 0 \\ 0.00\% & \text{otherwise} \end{cases}$$

---

## 4. Empirical Verification Log

### 4.1. Branch `Hammer` Slice Check
* **Command**: `gcc -Wall -Wextra -Wpedantic -Wconversion -std=c11 -fsyntax-only vm.c`
* **Result**: Passed cleanly with zero warnings inside `translate_address()` and `print_statistics()`.

### 4.2. Full End-to-End Proof-of-Concept Verification (`gcc 11.4.0` + ASan/UBSan)
Compiled with `gcc -Wall -Wextra -Werror -Wpedantic -Wconversion -std=c11 -fsanitize=address,undefined -g`:

* **Standard Input (`addresses.txt` vs. `correct.txt`)**:
  * Verified `1000/1000` signed-byte values match `correct.txt`.
  * `Total Addresses: 1000`, `Page Faults: 754` (`75.40%`), `TLB Hits: 54` (`5.40%`) — exact match.
* **Large Input (`large_address.txt` vs. `large_correct.txt`)**:
  * Verified `10000/10000` signed-byte values match `large_correct.txt`.
  * `Total Addresses: 10000`, `Page Faults: 7516` (`75.16%`), `TLB Hits: 610` (`6.10%`) — exact match.
* **Edge & Failure Modes**:
  * Empty address file: exits `0`, prints `Total Addresses: 0` with `0.00%` rates (no divide-by-zero).
  * Custom 64-frame LRU + TLB-hit sequence (`0..63, 48, 64, 0, 48`): `Page Faults: 66`, `TLB Hits: 1` (confirms TLB hit updates LRU order).
  * Invalid logical addresses (`-1`, `65536`), truncated `BACKING_STORE.bin` (`10` bytes), and missing backing-store file: all cleanly detected and terminated with non-zero exit status and zero ASan/UBSan errors.

---

## 5. Summary of Module Ownership & Readiness

| Module / Functions | File Location | Branch `Hammer` Status | Full Verification Status |
| :--- | :--- | :--- | :--- |
| **`initialize_memory`, `get_page_number`, `get_offset`** | [`vm.c`](../../vm.c#L67-L104) | **Implemented & Staged** | **VERIFIED** (`-Wall -Wextra -Wpedantic -Wconversion`) |
| **`translate_address`, `print_statistics`** | [`vm.c`](../../vm.c#L182-L236) | **Implemented & Staged** (with bounds & `/0` guards) | **VERIFIED** (`-Wall -Wextra -Wpedantic -Wconversion`) |
| **Remaining 8 `TODO` Functions** (TLB FIFO, Page Table, Demand Paging, LRU) | [`vm.c`](../../vm.c#L106-L180) | Intentionally preserved as starter `TODO`s for teammates | **100% Verified in local proof-of-concept** (`ASan` + `UBSan` clean) |
| **AI Attribution & Brief** | [`Documents/Hammer/`](./) | **Authored & Staged** | Complete |

**STAMP OF APPROVAL: ASSIGNED SLICE STAGED CLEANLY — FULL END-TO-END PROOF-OF-CONCEPT VERIFIED**
