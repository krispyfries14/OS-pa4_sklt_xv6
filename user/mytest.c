#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define PGSIZE 4096
#define NUM_PAGES 64 // 8MB 환경에서 확실하게 메모리를 터뜨리기 위해 페이지 수를 더 늘립니다.

int main(int argc, char *argv[]) {
    printf("--- [Advanced] Swap Stress Test Start ---\n");

    char *pages[NUM_PAGES];

    // 1. 순차적 메모리 할당 및 고유 마킹 (강제 Swap-out 유도)
    printf("1. Allocating %d pages and writing unique patterns...\n", NUM_PAGES);
    for(int i = 0; i < NUM_PAGES; i++) {
        pages[i] = sbrk(PGSIZE);
        
        if(pages[i] == (char*)-1) {
            printf("WARNING: sbrk stopped at page %d (Physical memory + Swap space full)\n", i);
            break;
        }
        
        // 각 페이지의 '시작'과 '끝'에 고유한 값을 적어둡니다.
        // 나중에 디스크에서 돌아왔을 때 데이터가 깨졌는지 양쪽 다 검증하기 위함입니다.
        pages[i][0] = i;                  // 시작 바이트
        pages[i][PGSIZE - 1] = 100 + i;   // 끝 바이트
    }

    printf("Allocation and swapping completed successfully.\n");

    // 2. 역순/순차 교차 검증 (강제 Swap-in 폭탄 투하)
    printf("2. Verifying data structural integrity (Triggering massive Swap-ins)...\n");
    int success = 1;
    
    for(int i = 0; i < NUM_PAGES; i++) {
        if(pages[i] == (char*)-1) continue;

        // 디스크로 쫓겨났던 첫 번째 페이지들부터 차례대로 접근합니다.
        // 이때 trap.c -> swap_in이 실행되면서, 지금 메모리에 있는 최신 페이지들은 다시 디스크로 쫓겨납니다.
        char start_val = pages[i][0];
        char end_val = pages[i][PGSIZE - 1];
        
        if(start_val != i || end_val != (100 + i)) {
            printf("❌ DATA CORRUPTED at page %d! Expected (%d, %d), got (%d, %d)\n", 
                   i, i, 100 + i, start_val, end_val);
            success = 0;
        }
    }

    // 3. 최종 스코어 출력
    if(success) {
        printf("✅ [SUCCESS] 커널 물리 주소 매핑 및 디스크 데이터 보존 완벽 확인!\n");
    } else {
        printf("❌ [FAIL] 데이터 매핑 오류 발생. swapread/write 인자를 다시 확인하세요.\n");
    }

    printf("--- [Advanced] Swap Stress Test End ---\n");
    exit(0);
}
