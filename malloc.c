#include <stdio.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/resource.h>
#include <stdlib.h>
#include <time.h>
#include <sys/wait.h>
#include <stdint.h>

#define PAGESIZE 4096
int heapsize = 0;
typedef unsigned char BYTE;
typedef struct chunkhead
{
    unsigned int size;
    unsigned int info;
    unsigned char *next, *prev;
}chunkhead;

//pointer to start of memory
chunkhead *head = NULL;

unsigned char *mymalloc(unsigned int size)
{
    BYTE *p = 0;
    chunkhead *chunk = 0;
    chunkhead *ch = head;
    chunkhead *prev_ch = 0;

    //multiples of 1024
    unsigned int pg = (size + sizeof(chunkhead)) / PAGESIZE;
    unsigned int x = 0;
    if (pg == 0)
        size = PAGESIZE;
    else
        size = ((int)pg+1) * PAGESIZE;

    //if heap is empty
    if (heapsize == 0)
    {
        //first chunk set as head
        head = (chunkhead*)sbrk(0);
        sbrk(size);
        ch = head;
        ch -> info = 1;
        ch -> size = size;
        ch -> prev = 0;
        ch -> next = 0;
        heapsize = size;
        return (BYTE*)ch + (sizeof(chunkhead));
    }
    if (ch -> info == 0)
    {
        if (ch -> size == size)
        {
            ch -> info = 1;
            return (BYTE*)ch + (sizeof(chunkhead));
        }
    }
    //increment through for free space 
    for (;(ch -> next) != 0; ch = (chunkhead*)(ch -> next))
    {
        if (ch -> info == 1)
        {
            prev_ch = ch;
            continue;
        }
        if (ch -> size < size)
        {
            prev_ch = ch;
            continue;
        }
        if (ch -> info == 0)
        {
            if ( ch -> size == size)
            {
                ch -> info = 1;
                return (BYTE*)ch + (sizeof(chunkhead));
            }
            else if (ch -> size > size)
            {
                if (x == 0 || x > ch -> size)
                {
                    chunk = (chunkhead*)((BYTE*)ch + (ch -> size) + sizeof(chunkhead) - (size + sizeof(chunkhead)));
                    p = (BYTE*) ch;
                    x = ch -> size;
                }
            }
        }
    }
    if (x == 0)
    {
        sbrk(size);
        heapsize += size + sizeof(chunkhead);
        prev_ch = ch;
        ch = (chunkhead*)((BYTE*)ch + ch -> size);
        ch -> info = 1;
        ch -> size = size;
        ch -> next = 0;
        ch -> prev = (BYTE*)prev_ch;
        prev_ch -> next = (BYTE*)ch;
        return (BYTE*)ch + sizeof(chunkhead);
    }
    else if (x != 0)
    {
        ch = (chunkhead*) p;
        prev_ch = (chunkhead*) ch -> next;
        chunk -> info = 1;
        ch -> info = 0;
        ch -> size -= size + sizeof(chunkhead);
        chunk -> prev = (BYTE*) ch;
        chunk -> size = size;
        ch -> next = (BYTE*)chunk;
        chunk -> next = (BYTE*)prev_ch;
        prev_ch -> prev = (BYTE*)chunk;
        return (BYTE*)ch + sizeof(chunkhead);
    }
    return 0;
}


void myfree(unsigned char *address)
{
    chunkhead *startofheap = head;
    chunkhead *ch = (chunkhead*)(address - sizeof(chunkhead));
    chunkhead *next_chunk= ((chunkhead*)(ch -> next));
    chunkhead *prev_chunk = ((chunkhead*)(ch -> prev));
    ch -> info = 0;

    if (next_chunk == 0)
    {
        heapsize -= ch -> size;
        BYTE *p = sbrk(0);
        brk((BYTE*)p - (ch -> size - sizeof(chunkhead)));
        
        if (heapsize == 0)
        {
            brk(head);
            head = 0;
        }
        if (prev_chunk == 0)
        {
            heapsize = 0;
            brk(head);
            head = 0;
        }

        if (prev_chunk -> info == 0)
        {
            if (prev_chunk ->prev == 0)
            {
                heapsize = 0;
                head = 0;
            }
            else
            {
                prev_chunk = (chunkhead*)(prev_chunk -> prev);
                prev_chunk -> next = 0;
            }
        }
        else
            prev_chunk -> next = ch -> next;

    }
    else if (((chunkhead*)(ch -> prev)) == 00)
    {
        if (((chunkhead*)(ch -> next)) -> info == 0)
        {
            ch -> size += next_chunk -> size + sizeof(chunkhead);
            ch -> next = next_chunk -> next;
            ch -> prev = 0;
            if (((chunkhead*)(ch -> next)) != 0)
                ((chunkhead*)(ch -> next)) -> prev = (BYTE*)ch;
        }
        else if (((chunkhead*)(ch -> next)) -> info != 0)
            ch -> info = 0;
    }
    else if (((chunkhead*)(ch -> next)) -> info == 0)
    {
        if (((chunkhead*)(ch -> prev)) -> info == 0)
        {
            ch -> size += (next_chunk -> size) + (prev_chunk -> size) + sizeof(chunkhead)+ sizeof(chunkhead);
            if (((chunkhead*)(prev_chunk -> prev)) != 0)
                ((chunkhead*)(prev_chunk -> prev)) -> next = (BYTE*)ch;
            if (((chunkhead*)(next_chunk -> next)) != 0)
                ((chunkhead*)(next_chunk -> next)) -> prev = (BYTE*)ch;
            ch -> prev = prev_chunk -> prev;
            ch -> next = next_chunk -> next;
            
            prev_chunk -> size = ch -> size;
            prev_chunk -> prev = ch -> prev;
            prev_chunk -> next = ch -> next;
        }
    }
    else if (prev_chunk -> info == 0)
    {
        prev_chunk -> size += ch -> size;
        if (((chunkhead*)(prev_chunk -> prev)) != 0)
            ((chunkhead*)(prev_chunk -> prev)) -> next = (BYTE*)prev_chunk;
        if (((chunkhead*)(next_chunk -> next)) != 0)
            ((chunkhead*)(ch -> next)) -> prev = (BYTE*)prev_chunk;
        prev_chunk -> next = ch -> next;
        next_chunk -> prev = (BYTE*)prev_chunk;
    }
    else if (next_chunk -> info == 0) 
    {
        ch -> size += next_chunk -> size + sizeof(chunkhead);
        ch -> next = next_chunk -> next;
        if (((chunkhead*)(ch -> next)) != 0)
            ((chunkhead*)(ch -> next)) -> prev = (BYTE*)ch;
    }
}

chunkhead* get_last_chunk() //you can change it when you aim for performance
{
    if(!head) //I have a global void *startofheap = NULL;
        return NULL;
    chunkhead* ch = (chunkhead*)head;
    for (; ch->next; ch = (chunkhead*)ch->next);
    return ch;
}

void analyze()
{
    printf("\n--------------------------------------------------------------\n"); 
    if(!head)
    {
        printf("no heap");
       return;
    }
    chunkhead* ch = (chunkhead*)head;
    for (int no=0; ch; ch = (chunkhead*)ch->next,no++)
    {
        printf("%d | current addr: %x |", no, (BYTE*)ch);
        printf("size: %d | ", ch->size);
        printf("info: %d | ", ch->info);
        printf("next: %x | ", ch->next);
        printf("prev: %x", ch->prev);
        printf("      \n");
    }
    printf("program break on address: %x\n",sbrk(0));
}

int main()
{
    BYTE* a[100];
    analyze();
    clock_t ca, cb;
    ca = clock();
    for (int i =0; i<100; i++)
        a[i] = mymalloc(1000);
    for ( int i = 0; i < 90; i++)
        myfree(a[i]);
    analyze();
    myfree(a[95]);
    a[95] = mymalloc(1000);
    analyze();
    for (int i = 90; i < 100; i++)
        myfree(a[i]);
    analyze();
    cb = clock();
    printf("\nduration; % f\n", (double)(cb - ca));

}