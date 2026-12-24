/* Gate A, Windows, third run: shows whether full page heap is in force for
   this image. It writes one byte past the end of a 16-byte heap block. With
   full page heap the block ends at a guard page and the write stops the
   process with an access violation (0xC0000005); without it the write lands
   on the next block's header and the process ends normally, as long as no
   heap call follows, which is why the block is not freed. */
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    volatile char *p = malloc(16);
    printf("allocated\n");
    fflush(stdout);
    p[16] = 1;
    printf("wrote past the end: page heap is not in force\n");
    fflush(stdout);
    return 0;
}
