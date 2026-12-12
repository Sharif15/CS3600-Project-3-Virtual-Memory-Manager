/*
 * CS3600 - Virtual Memory Manager 
 * Physical memory: 64 frames; TLB: 16 entries
 * TLB replacement: FIFO; physical page replacement: LRU
 *
 * Team Name: The Fighting Mongooses
 *
 * Complete the TODO functions. This starter intentionally does not
 * implement address translation or replacement algorithms.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define PAGE_SIZE 256
#define NUM_PAGES 256
#define NUM_FRAMES 64
#define TLB_SIZE 16
#define PHYSICAL_MEMORY_SIZE (NUM_FRAMES * PAGE_SIZE)

typedef struct {
    int frame_number;
    int valid;
} PageTableEntry;

typedef struct {
    int page_number;
    int frame_number;
    int valid;
    unsigned long long insertion_order; /* For FIFO among valid entries */
} TLBEntry;

static PageTableEntry page_table[NUM_PAGES];
static TLBEntry tlb[TLB_SIZE];
static int8_t physical_memory[PHYSICAL_MEMORY_SIZE];
static int frame_to_page[NUM_FRAMES]; /* -1 means unused */

/* LRU: update last_access[page] on EVERY reference, even a TLB hit. */
static unsigned long long last_access[NUM_PAGES];
static unsigned long long access_clock = 0;

/* TLB FIFO: insertion order, not most recent lookup. */
static unsigned long long tlb_insertion_clock = 0;
static int next_free_frame = 0;

static unsigned long long total_addresses = 0;
static unsigned long long page_faults = 0;
static unsigned long long tlb_hits = 0;
static FILE *backing_store = NULL;

static void initialize_memory(void);
static int get_page_number(int logical_address);
static int get_offset(int logical_address);
static int search_tlb(int page_number);
static void update_tlb(int page_number, int frame_number);
static void invalidate_tlb(int page_number);
static int search_page_table(int page_number);
static void load_page(int page_number, int frame_number);
static void update_lru(int page_number);
static int lru_page_replacement(void);
static int handle_page_fault(int page_number);
static int translate_address(int logical_address);
static void print_statistics(void);

static void initialize_memory(void)
{
    for (int i = 0; i < NUM_PAGES; i++) {
        page_table[i].frame_number = -1;
        page_table[i].valid = 0;
        last_access[i] = 0;
    }

    for (int i = 0; i < TLB_SIZE; i++) {
        tlb[i].page_number = -1;
        tlb[i].frame_number = -1;
        tlb[i].valid = 0;
        tlb[i].insertion_order = 0;
    }

    for (int i = 0; i < NUM_FRAMES; i++) {
        frame_to_page[i] = -1;
    }

    memset(physical_memory, 0, sizeof(physical_memory));

    access_clock = 0;
    tlb_insertion_clock = 0;
    next_free_frame = 0;
    total_addresses = 0;
    page_faults = 0;
    tlb_hits = 0;
}

static int get_page_number(int logical_address)
{
    return (logical_address >> 8) & 0xFF;
}

static int get_offset(int logical_address)
{
    return logical_address & 0xFF;
}

static int search_tlb(int page_number)
{
    for (int i = 0; i < TLB_SIZE; i++){
    	if (tlb[i].valid == 1 && tlb[i].page_number == page_number){
    		return tlb[i].frame_number;
    	}
    }
    return -1;
}

static void update_tlb(int page_number, int frame_number)
{
    int slot = -1;
    for(int i = 0; i < TLB_SIZE; i++){
    	if(tlb[i].valid == 1 && tlb[i].page_number == page_number){
			tlb[i].frame_number = frame_number;
			return;
		}
    }

    for (int i = 0; i < TLB_SIZE; i++){
				if(tlb[i].valid == 0){
					slot = i;
					break;
				}
}
    if(slot == -1){

    	slot = 0;

    	for (int i = 1; i < TLB_SIZE; i++){
			if(tlb[i].insertion_order < tlb[slot].insertion_order){
				slot = i;
			}
		}
    }

    tlb[slot].page_number = page_number;
    tlb[slot].frame_number = frame_number;
    tlb[slot].valid = 1;
    tlb[slot].insertion_order = tlb_insertion_clock++;
}

static void invalidate_tlb(int page_number)
{
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].valid && tlb[i].page_number == page_number) {
            tlb[i].valid = 0;
            tlb[i].page_number = -1;
            tlb[i].frame_number = -1;
            tlb[i].insertion_order = 0;
        }
    }
}


static int search_page_table(int page_number)
{
    if (page_number < 0 || page_number >= NUM_PAGES) {
        return -1;
    }

    if (page_table[page_number].valid) {
        return page_table[page_number].frame_number;
    }

    return -1;
}

static void load_page(int page_number, int frame_number)
{
    long backing_store_offset = (long)page_number * PAGE_SIZE;
    long physical_memory_offset = (long)frame_number * PAGE_SIZE;

    if (fseek(backing_store, backing_store_offset, SEEK_SET) != 0) {
        perror("Error seeking backing store");
        exit(EXIT_FAILURE);
    }

    size_t bytes_read = fread(
        &physical_memory[physical_memory_offset],
        sizeof(int8_t),
        PAGE_SIZE,
        backing_store
    );

    if (bytes_read != PAGE_SIZE) {
        if (ferror(backing_store)) {
            perror("Error reading backing store");
        } else {
            fprintf(stderr, "Unexpected end of backing store while loading page %d\n",
                    page_number);
        }

        exit(EXIT_FAILURE);
    }
}

static void update_lru(int page_number)
{
    access_clock++;
    last_access[page_number] = access_clock;
}

static int lru_page_replacement(void)
{
    int victim_frame = 0;
    int victim_page = frame_to_page[0];
    unsigned long long min_time = last_access[victim_page];

    for (int f = 1; f < NUM_FRAMES; f++) {
        int page = frame_to_page[f];
        if (last_access[page] < min_time) {
            min_time = last_access[page];
            victim_frame = f;
            victim_page = page;
        }
    }

    page_table[victim_page].valid = 0;
    page_table[victim_page].frame_number = -1;
    invalidate_tlb(victim_page);
    frame_to_page[victim_frame] = -1;

    return victim_frame;
}

static int handle_page_fault(int page_number)
{
    page_faults++;

    int frame_number;

    /* Use an unused frame if one is available. */
    if (next_free_frame < NUM_FRAMES) {
        frame_number = next_free_frame;
        next_free_frame++;
    }
    else {
        /* Physical memory is full: replace the LRU page. */
        frame_number = lru_page_replacement();
    }

    /* Load the requested page into the selected frame. */
    load_page(page_number, frame_number);

    /* Update the page table. */
    page_table[page_number].frame_number = frame_number;
    page_table[page_number].valid = 1;

    /* Update the frame-to-page mapping. */
    frame_to_page[frame_number] = page_number;

    return frame_number;
}

static int translate_address(int logical_address)
{
    int page_number = get_page_number(logical_address);
    int offset = get_offset(logical_address);
    if (page_number < 0 || page_number >= NUM_PAGES ||
        offset < 0 || offset >= PAGE_SIZE) {
        fprintf(stderr, "Invalid decoded address (%d -> p=%d, d=%d)\n",
                logical_address, page_number, offset);
        exit(EXIT_FAILURE);
    }

    int frame_number = search_tlb(page_number);
    if (frame_number != -1) {
        tlb_hits++;
    } else {
        frame_number = search_page_table(page_number);
        if (frame_number == -1) {
            frame_number = handle_page_fault(page_number);
        }
        update_tlb(page_number, frame_number);
    }

    if (frame_number < 0 || frame_number >= NUM_FRAMES) {
        fprintf(stderr, "Invalid frame number %d for page %d\n",
                frame_number, page_number);
        exit(EXIT_FAILURE);
    }

    update_lru(page_number);

    int physical_address = (frame_number * PAGE_SIZE) + offset;
    int8_t value = physical_memory[physical_address];
    printf("Logical Address: %d, Physical Address: %d, Value: %d\n",
           logical_address, physical_address, (int)value);

    return physical_address;
}

static void print_statistics(void)
{
    double page_fault_rate = (total_addresses > 0)
        ? ((double)page_faults / (double)total_addresses) * 100.0
        : 0.0;
    double tlb_hit_rate = (total_addresses > 0)
        ? ((double)tlb_hits / (double)total_addresses) * 100.0
        : 0.0;

    printf("\n========== Performance Statistics ==========\n\n");
    printf("Total Addresses: %llu\n", total_addresses);
    printf("Page Faults: %llu\n", page_faults);
    printf("Page Fault Rate: %.2f%%\n", page_fault_rate);
    printf("TLB Hits: %llu\n", tlb_hits);
    printf("TLB Hit Rate: %.2f%%\n\n", tlb_hit_rate);
    printf("============================================\n");
}

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s BACKING_STORE.bin addresses.txt\n", argv[0]);
        return EXIT_FAILURE;
    }

    backing_store = fopen(argv[1], "rb");
    if (backing_store == NULL) {
        perror("Error opening backing store");
        return EXIT_FAILURE;
    }

    FILE *address_file = fopen(argv[2], "r");
    if (address_file == NULL) {
        perror("Error opening address file");
        fclose(backing_store);
        return EXIT_FAILURE;
    }

    initialize_memory();
    int logical_address;
    while (fscanf(address_file, "%d", &logical_address) == 1) {
        if (logical_address < 0 || logical_address > 65535) {
            fprintf(stderr, "Invalid logical address: %d\n", logical_address);
            fclose(address_file);
            fclose(backing_store);
            return EXIT_FAILURE;
        }
        total_addresses++;
        translate_address(logical_address);
    }

    if (ferror(address_file)) {
        perror("Error reading address file");
        fclose(address_file);
        fclose(backing_store);
        return EXIT_FAILURE;
    }

    print_statistics();
    fclose(address_file);
    fclose(backing_store);
    return EXIT_SUCCESS;
}
