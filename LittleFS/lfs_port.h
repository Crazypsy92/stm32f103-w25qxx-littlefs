#ifndef _LFS_PORT_H
#define _LFS_PORT_H

#include <stdint.h>
#include <stdbool.h>
#include "lfs.h"
#include "w25qxx.h"

/* 可选：重要数据标志，=1 时挂载失败自动格式化 */
extern uint8_t g_lfs_allow_format;

/* 大文件分块打印缓存大小 */
#define CHUNK  64

#ifndef W25Q256
#define W25Q256 0xEF18
#endif

/* ① 默认型号（运行时若识别到 g_flash.capacity 则自动覆盖） */
#define FLASH_MODEL    W25Q64     // 可选：W25Q64 / W25Q128 / W25Q256

/* ② 默认容量常量推导 */
#if  FLASH_MODEL == W25Q64
    #define FLASH_SIZE_BYTE   (8UL  * 1024 * 1024)   // 8 MB
#elif FLASH_MODEL == W25Q128
    #define FLASH_SIZE_BYTE   (16UL * 1024 * 1024)   // 16 MB
#elif FLASH_MODEL == W25Q256
    #define FLASH_SIZE_BYTE   (32UL * 1024 * 1024)   // 32 MB
#else
    #error "Unsupported FLASH_MODEL"
#endif

#define FLASH_BLOCK_SIZE    W25QXX_SECTOR_SIZE
#define FLASH_BLOCK_COUNT   (FLASH_SIZE_BYTE / FLASH_BLOCK_SIZE)

/* ③ 底层块设备接口（统一用 W25QXX 前缀） */
int W25QXX_lfs_read(const struct lfs_config *c, lfs_block_t block,
                    lfs_off_t off, void *buffer, lfs_size_t size);
int W25QXX_lfs_prog(const struct lfs_config *c, lfs_block_t block,
                    lfs_off_t off, const void *buffer, lfs_size_t size);
int W25QXX_lfs_erase(const struct lfs_config *c, lfs_block_t block);
int W25QXX_lfs_sync(const struct lfs_config *c);

/* ④ 文件系统生命周期与测试/文件操作接口 */
int      LFS_Init(void);
int      LFS_DeInit(void);
int      LFS_Format(void);
bool     LFS_IsMounted(void);
int32_t  LFS_GetUsedBlocks(void);
uint32_t LFS_GetTotalBlocks(void);
int      LFS_SelfTest(void);
void     LFS_Test(void);
void     LFS_ListDir(const char *path);
int      LFS_Delete(const char *path);
int      LFS_WriteFile(const char *path, const void *data, uint32_t len);
int      LFS_ReadFile(const char *path, void *buf, uint32_t max_len, uint32_t *out_len);
int      LFS_ReadWholeFile(const char *path, uint8_t **out_buf, uint32_t *out_len);
int      LFS_PrintFile(const char *path);

/* 给外部使用的配置表声明 */
extern struct lfs_config cfg_W25QXX;

#endif /* _LFS_PORT_H */
