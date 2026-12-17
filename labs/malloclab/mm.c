/*
 * mm-naive.c - The fastest, least memory-efficient malloc package.
 *
 * In this naive approach, a block is allocated by simply incrementing
 * the brk pointer.  A block is pure payload. There are no headers or
 * footers.  Blocks are never coalesced or reused. Realloc is
 * implemented directly using mm_malloc and mm_free.
 *
 * NOTE TO STUDENTS: Replace this header comment with your own header
 * comment that gives a high level description of your solution.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "memlib.h"
#include "mm.h"

/*********************************************************
 * NOTE TO STUDENTS: Before you do anything else, please
 * provide your team information in the following struct.
 ********************************************************/
team_t team = {
    /* Team name */
    "hdy",
    /* First member's full name */
    "Doyeon Hwang",
    /* First member's email address */
    "fwangdo35@naver.com",
    /* Second member's full name (leave blank if none) */
    "",
    /* Second member's email address (leave blank if none) */
    ""};

/* single word (4) or double word (8) alignment */
#define ALIGNMENT 8

/* rounds up to the nearest multiple of ALIGNMENT */
#define ALIGN(size) (((size) + (ALIGNMENT - 1)) & ~0x7)

#define SIZE_T_SIZE (ALIGN(sizeof(size_t)))

/* Basic constants and macros */
#define WSIZE 4 /* Word and header/footer size (bytes) */
#define DSIZE 8 /* Double word size (bytes) */
#define PTRSIZE 8
#define CHUNKSIZE (1 << 12) /* Extend heap by this amount (bytes) */

#define MAX(x, y) ((x) > (y) ? (x) : (y))
#define PACK(size, alloc) ((size) | (alloc))

#define GET(p) (*(unsigned int*)(p))
#define PUT(p, val) (*(unsigned int*)(p) = (val))

#define GET_SIZE(p) (GET(p) & ~0x7)
#define GET_ALLOC(p) (GET(p) & 0x1)
#define GET_PREV_ALLOC(p) (GET(p) & 0x2)

#define HDRP(bp) ((char*)(bp) - WSIZE)
#define FTRP(bp) ((char*)(bp) + GET_SIZE(HDRP(bp)) - DSIZE)

#define NEXT_BLKP(bp) ((char*)(bp) + GET_SIZE(((char*)(bp) - (PTRSIZE * 2) - WSIZE)))
#define PREV_BLKP(bp) ((char*)(bp) - GET_SIZE(((char*)(bp) - (PTRSIZE * 2) - DSIZE)))

// spec of node in explicit lists
/*
sp--------------------------
WSZIE -> HEADER
----------------------------
PTRSIZE -> PRED_PTR(sp)
----------------------------
PTRSIZE -> SUCC_PTR(sp)
bp--------------------------
payload
----------------------------
WSIZE -> FOOTER
----------------------------
*/

// it should be the first place..
void* free_start = NULL;

// functions for explicit free lists.
// 1. get 'free' predecessor
static void*
get_free_pred(void* bp)
{
    // input is bp
    return (char*)bp - (DSIZE * 2);
}

// 2. get 'free' successor.
static void*
get_succ_pred(void* bp)
{
    // input is bp
    return (char*)bp - DSIZE;
}

// preliminaries.
static void*
get_bp_from_sp(void* sp, int is_free)
{
    // sp means starting point of "block"
    // this funciton should know the location of "payload" another known as block pointer.
    if (is_free)
    {
        return (void*)((char*)sp + WSIZE + PTRSIZE + PTRSIZE);
    }
    else
    {
        // return (void*)((char*)sp + WSIZE + PTRSIZE + PTRSIZE);
        return (void*)((char*)sp + WSIZE);
    }
}

static void*
get_sp_from_bp(void* bp, int is_free)
{
    // sp means starting point of "block"
    // this funciton should know the location of "payload" another known as block pointer.
    if (is_free)
    {
        return (void*)((char*)bp - WSIZE - PTRSIZE - PTRSIZE);
    }
    else
    {
        // return (void*)((char*)bp - WSIZE - PTRSIZE - PTRSIZE);
        return (void*)((char*)bp - WSIZE);
    }
}

// based on sp.
static void*
get_pred_ptr(void* sp)
{
    // it's for free node only.
    return (char*)sp + WSIZE;
}

static void*
get_succ_ptr(void* sp)
{
    // it's for free node only.
    return (char*)sp + WSIZE + PTRSIZE;
}

static void
place_free_lists(void* sp)
{
    // needed when you use "free"
    // place the block on the free start ptr.
    if (free_start == NULL)
    {
        free_start       = sp;
        void** curr_pred = (void**)(get_pred_ptr(sp));
        void** curr_succ = (void**)(get_succ_ptr(sp));
        *curr_pred       = NULL;
        *curr_succ       = NULL;
        return;
    }

    void** tmp         = (void**)free_start;
    void** before_pred = (void**)((char*)free_start + WSIZE);
    void** curr_succ   = (void**)(get_succ_ptr(sp));
    *curr_succ         = tmp;
    *before_pred       = sp;
    void** curr_pred   = (void**)(get_pred_ptr(sp));
    *curr_pred         = NULL;

    // done.
    free_start = sp;
}

static void
place_forward(void* sp)
{
    // 이 함수는 병합을 보다 쉽게 하기 위한 함수임.
    // free lists 에서 인자로 들어온 블록을 지우고, 맨 앞으로 이동시키는 역할을 수행함.

    void** curr_pred = get_pred_ptr(sp);
    void** curr_succ = get_succ_ptr(sp);
    // pred가 없는 경우 -> sp == free_start.
    if (*curr_pred == NULL)
    {
        // fprintf(stderr, "sp=%p, free_start=%p\n", sp, free_start);
        assert(sp == free_start);
        return;
    }
    // succ가 없는 경우. -> 마지막.
    if (*curr_succ == NULL)
    {
        // pred는 반드시 있음. pred의 succ를 null로 만들어주어야.
        void** pred_succ = get_succ_ptr(*curr_pred);
        *pred_succ       = NULL;
    }
    else
    {
        // pred, succ 모두 존재하는 경우.
        // 1. pred <-> succ 연결. pred의 succ와, succ의 pred를 잘 잇고.
        void** pred_succ = get_succ_ptr(*curr_pred);
        void** succ_pred = get_pred_ptr(*curr_succ);
        *pred_succ       = *curr_succ;
        *succ_pred       = *curr_pred;
    }
    // sp를 맨 앞으로.
    // sp의 succ를 old start로,
    // old start의 pred를 sp로.
    // free start는 sp로.
    void* old_start       = free_start;
    free_start            = sp;
    void** old_start_pred = get_pred_ptr(old_start);
    *old_start_pred       = sp;
    *curr_succ            = old_start;
    *curr_pred            = NULL;
}

// vars.
static char* heap_listp = NULL;

static void*
coalesce(void* bp)
{
    size_t prev_alloc = GET_ALLOC(FTRP(PREV_BLKP(bp)));
    size_t next_alloc = GET_ALLOC(HDRP(NEXT_BLKP(bp)));
    size_t size       = GET_SIZE(HDRP(bp));

    if (prev_alloc && next_alloc)
    { /* Case 1 */
        return bp;
    }

    else if (prev_alloc && !next_alloc)
    { /* Case 2 */
        size += GET_SIZE(HDRP(NEXT_BLKP(bp)));
        PUT(HDRP(bp), PACK(size, 0));
        PUT(FTRP(bp), PACK(size, 0));
    }
    else if (!prev_alloc && next_alloc)
    { /* Case 3 */
        size += GET_SIZE(HDRP(PREV_BLKP(bp)));
        PUT(FTRP(bp), PACK(size, 0));
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
        bp = PREV_BLKP(bp);
    }
    else
    { /* Case 4 */
        size += GET_SIZE(HDRP(PREV_BLKP(bp))) + GET_SIZE(FTRP(NEXT_BLKP(bp)));
        PUT(HDRP(PREV_BLKP(bp)), PACK(size, 0));
        PUT(FTRP(NEXT_BLKP(bp)), PACK(size, 0));
        bp = PREV_BLKP(bp);
    }
    return bp;
}

static void*
coalesce_explicit(void* sp)
{
    // we should return block point(bp) which is starting point of payload.
    /*
        기존: start → A → 대상1 → X → Y → Z → 대상2 → B
        재배치: start → X → Y → Z → A → 대상1 → 대상2 → B
        pred, succ -> 논리적 연결관계
        prev, next -> 물리적 연결관계(주소 인접)

        1. 첫 번째 노드는 반드시 pred가 null, 마지막 노드는 반드시 succ가 null.
        2. null은 allocated로 취급한다. 병합할 수 없으니까.
    */
    size_t original_size = GET_SIZE(sp);
    size_t size          = original_size;
    size_t prev_size     = GET_SIZE((char*)sp - WSIZE);
    // void*  prev_header   = (char*)sp - prev_size;
    void* next_header = (char*)sp + size;

    size_t prev_alloc = GET_PREV_ALLOC(sp);
    size_t next_alloc = GET_ALLOC(next_header);

    if (prev_alloc && next_alloc)
    { /* Case 1 */
        return get_bp_from_sp(sp, 1);
    }
    else if (prev_alloc && !next_alloc)
    { /* Case 2 -> curr + next. */
        place_forward(next_header);
        place_forward(sp);

        size += GET_SIZE(next_header);
        void* curr_header = sp;
        void* next_footer = (char*)sp + size - WSIZE;
        PUT(curr_header, PACK(size, 0));
        PUT(next_footer, PACK(size, 0));

        // connection. curr_succ -> next_succ, next_succ_prev -> curr_sp.
        void** next_succ = get_succ_ptr(next_header);
        void** curr_succ = get_succ_ptr(sp);
        *curr_succ       = *next_succ;
        if (*next_succ != NULL)
        {
            void** next_succ_prev = get_pred_ptr(*next_succ);
            *next_succ_prev       = sp;
        }
        sp = curr_header; // redundant.
    }
    else if (!prev_alloc && next_alloc)
    { /* Case 3 */
        place_forward(sp);
        place_forward(prev_header);

        size += GET_SIZE(prev_header);
        void* curr_footer = (char*)sp + original_size - WSIZE;
        PUT(prev_header, PACK(size, 0));
        PUT(curr_footer, PACK(size, 0));

        // connection. pred_succ -> curr_succ
        void** prev_succ = get_succ_ptr(prev_header);
        void** curr_succ = get_succ_ptr(sp);
        *prev_succ       = *curr_succ;
        if (*curr_succ != NULL)
        {
            void** curr_succ_prev = get_pred_ptr(*curr_succ);
            *curr_succ_prev       = prev_header;
        }
        sp = prev_header;
    }
    else
    { /* Case 4 */
        // packing.
        place_forward(next_header);
        place_forward(sp);
        place_forward(prev_header);

        size_t next_size   = GET_SIZE(next_header);
        void*  next_footer = (char*)next_header + next_size - WSIZE;
        size += GET_SIZE(prev_header) + GET_SIZE(next_header);
        PUT(prev_header, PACK(size, 0));
        PUT(next_footer, PACK(size, 0));

        //
        void** prev_succ = get_succ_ptr(prev_header);
        void** next_succ = get_succ_ptr(next_header);
        *prev_succ       = *next_succ;
        if (*next_succ != NULL)
        {
            void** next_succ_prev = get_pred_ptr(*next_succ);
            *next_succ_prev       = prev_header;
        }
        sp = prev_header;
    }
    return get_bp_from_sp(sp, 1);
}

static void*
extend_heap(size_t words)
{
    char*  bp;
    size_t size;
    /* Allocate an even number of words to maintain alignment */
    size = (words % 2) ? (words + 1) * WSIZE : words * WSIZE;
    if ((long)(bp = mem_sbrk(size)) == -1) return NULL;
    PUT(HDRP(bp), PACK(size, 0));         /* Free block header */
    PUT(FTRP(bp), PACK(size, 0));         /* Free block footer */
    PUT(HDRP(NEXT_BLKP(bp)), PACK(0, 1)); /* New epilogue header */
    return coalesce(bp);
}

static void*
extend_heap_explicit(size_t words)
{
    char*  temp;
    size_t size;
    /* Allocate an even number of words to maintain alignment */
    size = (words % 2) ? (words + 1) * WSIZE : words * WSIZE;
    if ((long)(temp = mem_sbrk(size)) == -1) return NULL;

    void* header = (char*)temp - WSIZE;
    void* footer = (char*)header + size - WSIZE;
    PUT(header, PACK(size, 0));             /* Free block header */
    PUT(footer, PACK(size, 0));             /* Free block footer */
    PUT((char*)footer + WSIZE, PACK(0, 1)); /* New epilogue header */

    // consider free lists.
    void** curr_pred = get_pred_ptr(header);
    void** curr_succ = get_succ_ptr(header);
    *curr_pred       = NULL;
    if (free_start == NULL)
    {
        *curr_succ = NULL;
    }
    else
    {
        char*  succ      = free_start;
        void** succ_pred = get_pred_ptr(free_start);
        *succ_pred       = header;
        *curr_succ       = succ;
    }
    free_start = header;

    return coalesce_explicit(header);
}

/*
 * mm_init - initialize the malloc package.
 */
int
mm_init(void)
{
    // fprintf(stderr, "[LOG]: init starts\n");

    free_start = NULL;
    if ((heap_listp = mem_sbrk(4 * WSIZE)) == (void*)-1)
    {
        return -1;
    }

    // align block.
    PUT(heap_listp, 0);
    // prologue.
    PUT(heap_listp + (1 * WSIZE), PACK(DSIZE, 1));
    PUT(heap_listp + (2 * WSIZE), PACK(DSIZE, 1));
    // epilogue.
    PUT(heap_listp + (3 * WSIZE), PACK(0, 1));
    heap_listp += (2 * WSIZE);
    if (extend_heap_explicit(CHUNKSIZE / WSIZE) == NULL)
    {
        return -1;
    }

    return 0;
}

static void*
find_fit(size_t asize)
{
    // return bp.
    char* sp     = mem_heap_lo(); // start point.
    int   offset = 4;
    char* bp     = sp + (offset * WSIZE); // the first bp

    while (1)
    {
        if (GET_ALLOC(HDRP(bp)))
        {
            if (GET_SIZE(HDRP(bp)) == 0)
            {
                return NULL;
            }
            bp = NEXT_BLKP(bp);
        }
        else
        {
            if (GET_SIZE(HDRP(bp)) >= asize)
            {
                return bp;
            }
            else
            {
                bp = NEXT_BLKP(bp);
            }
        }
    }
}

static void*
find_fit_explicit(size_t asize)
{
    // return bp.
    if (free_start == NULL)
    {
        return NULL;
    }

    void* curr_sp = free_start;

    while (1)
    {
        size_t size = GET_SIZE(curr_sp);

        // check the size.
        if (size >= asize)
        {
            // it's free before calling place_explicit.
            void* curr_bp = get_bp_from_sp(curr_sp, 1);
            return curr_bp; // found.
        }

        // check whether the ptr is the end of free lists.
        // note that we should check before going to next ptr.
        void** curr_succ = get_succ_ptr(curr_sp);
        if (*curr_succ == NULL)
        {
            return NULL;
        }
        // next.
        curr_sp = *curr_succ;
    }
}

static void
place(void* bp, size_t asize)
{
    // asize means size which is needed including header and footer.
    size_t original_size = GET_SIZE(HDRP(bp));
    // note that, we need to ensure a memory size at least DSIZE.
    size_t left = original_size - asize;
    if (left >= 2 * DSIZE)
    {
        // goal.
        char* header = HDRP(bp);
        PUT(header, PACK(asize, 1));
        char* footer = FTRP(bp);
        PUT(footer, PACK(asize, 1));

        // new.
        void* next_bp     = NEXT_BLKP(bp);
        char* next_header = HDRP(next_bp);
        PUT(next_header, PACK(left, 0));
        char* next_footer = FTRP(next_bp);
        PUT(next_footer, PACK(left, 0));
    }
    else
    {
        char* header = HDRP(bp);
        PUT(header, PACK(original_size, 1));
        char* footer = FTRP(bp);
        PUT(footer, PACK(original_size, 1));
    }
    return;
}

static void
connect(void* sp, void* pred_sp, void* succ_sp)
{
    void** curr_pred = get_pred_ptr(sp);
    void** curr_succ = get_succ_ptr(sp);

    *curr_pred = pred_sp;
    *curr_succ = succ_sp;

    // 1. pred and succ are valid.
    if (pred_sp != NULL && succ_sp != NULL)
    {
        void** pred_succ = get_succ_ptr(pred_sp);
        void** succ_pred = get_pred_ptr(succ_sp);
        *pred_succ       = sp;
        *succ_pred       = sp;
    }
    // 2. pred valid, succ not valid
    else if (pred_sp != NULL && succ_sp == NULL)
    {
        void** pred_succ = get_succ_ptr(pred_sp);
        *pred_succ       = sp;
    }
    // 3. pred not valid, succ valid
    else if (pred_sp == NULL && succ_sp != NULL)
    {
        // succ is the only one free node.
        void** succ_pred = get_pred_ptr(succ_sp);
        *succ_pred       = sp;
        free_start       = sp;
    }
    // 4. both not valid.
    else
    {
        // there is only one free node.
        free_start = sp;
    }
}

static void
connect_no_split(void** pred_sp_, void** succ_sp_)
{
    void* pred_sp = *pred_sp_;
    void* succ_sp = *succ_sp_;

    // 1. pred and succ are valid.
    if (pred_sp != NULL && succ_sp != NULL)
    {
        void** pred_succ = get_succ_ptr(pred_sp);
        void** succ_pred = get_pred_ptr(succ_sp);
        *pred_succ       = succ_sp;
        *succ_pred       = pred_sp;
    }
    // 2. pred valid, succ not valid
    else if (pred_sp != NULL && succ_sp == NULL)
    {
        void** pred_succ = get_succ_ptr(pred_sp);
        *pred_succ       = succ_sp;
    }
    // 3. pred not valid, succ valid
    else if (pred_sp == NULL && succ_sp != NULL)
    {
        void** succ_pred = get_pred_ptr(succ_sp);
        *succ_pred       = pred_sp;
        free_start       = succ_sp;
    }
    // 4. both not valid.
    else
    {
        // no free block.
        free_start = NULL;
    }
}

static void
place_explicit(void* bp, size_t asize)
{
    // change memory into being allocated.
    // after this, it's "allocated"
    void*  sp            = get_sp_from_bp(bp, 1);
    size_t original_size = GET_SIZE(sp);
    size_t left          = original_size - asize;

    void* pred_sp = get_pred_ptr(sp);
    void* succ_sp = get_succ_ptr(sp);

    if (left >= 3 * DSIZE) // free need 24 bytes(header, footer, pred, succ)
    {
        // split.
        void** curr_pred = get_pred_ptr(sp);
        void** curr_succ = get_succ_ptr(sp);

        size_t to_pack = PACK(asize, 1);
        if (GET_PREV_ALLOC(sp))
        {
            to_pack = PACK(to_pack, 2);
        }
        PUT(sp, to_pack);

        // ne.
        void* next_header = (char*)(sp) + asize;
        PUT(next_header, PACK(left, 2));
        char* next_footer = (char*)next_header + left - WSIZE;
        PUT(next_footer, PACK(left, 2));

        // connection.
        connect(next_header, *curr_pred, *curr_succ);
    }
    else
    {
        // no split case.
        size_t to_pack = PACK(original_size, 1);
        if (GET_PREV_ALLOC(sp))
        {
            to_pack = PACK(to_pack, 2);
        }
        PUT(sp, to_pack);
        // connection.
        connect_no_split(pred_sp, succ_sp);
    }
    return;
}

/*
 * mm_malloc - Allocate a block by incrementing the brk pointer.
 *     Always allocate a block whose size is a multiple of the alignment.
 */

void*
convert_free_to_alloc(void* free_bp)
{
    return (void*)((char*)free_bp - (PTRSIZE * 2));
}

void*
mm_malloc(size_t size)
{
    // size -> payload size.
    size_t asize;      /* Adjusted block size */
    size_t extendsize; /* Amount to extend heap if no fit */
    char*  bp;

    /* Ignore spurious requests */
    if (size == 0) return NULL;

    /* Adjust block size to include overhead and alignment reqs. */
    if (size <= DSIZE)
        asize = 2 * DSIZE;
    else
        asize = DSIZE * ((size + (DSIZE) + (DSIZE - 1)) / DSIZE);

    /* Search the free list for a fit */
    if ((bp = find_fit_explicit(asize)) != NULL)
    {
        place_explicit(bp, asize);
        bp = convert_free_to_alloc(bp);
        return bp;
    }

    /* No fit found. Get more memory and place the block */
    extendsize = MAX(asize, CHUNKSIZE);
    // should change.
    if ((bp = extend_heap_explicit(extendsize / WSIZE)) == NULL)
    {
        return NULL;
    }
    place_explicit(bp, asize);
    bp = convert_free_to_alloc(bp);
    return bp;
}

/*
 * mm_free - Freeing a block does nothing.
 */
void
mm_free(void* bp)
{
    void*  sp   = get_sp_from_bp(bp, 0);
    size_t size = GET_SIZE(sp);

    void* header = sp;
    // size padding.
    void* footer = (char*)sp + size - WSIZE;
    PUT(header, PACK(size, 0));
    PUT(footer, PACK(size, 0));
    void* old_start = free_start;

    void** curr_pred = get_pred_ptr(sp);
    void** curr_succ = get_succ_ptr(sp);
    free_start       = sp;
    *curr_pred       = NULL;
    *curr_succ       = old_start;

    if (old_start != NULL)
    {
        void** old_start_pred = get_pred_ptr(old_start);
        *old_start_pred       = sp;
    }
    coalesce_explicit(sp); // changed.
}

/*
 * mm_realloc - Implemented simply in terms of mm_malloc and mm_free
 */
void*
mm_realloc(void* ptr, size_t size)
{
    if (ptr == NULL)
    {
        return mm_malloc(size);
    }
    if (size == 0)
    {
        mm_free(ptr);
        return NULL;
    }
    // size -> payload size.
    void*  oldptr = ptr;
    void*  newptr;
    size_t copySize;

    newptr = mm_malloc(size);
    if (newptr == NULL)
    {
        return NULL;
    }

    void* old_ptr_header = get_sp_from_bp(oldptr, 0);
    copySize             = GET_SIZE(old_ptr_header);
    if (size < copySize) copySize = size;
    memcpy(newptr, oldptr, copySize);
    mm_free(oldptr);
    return newptr;
}
