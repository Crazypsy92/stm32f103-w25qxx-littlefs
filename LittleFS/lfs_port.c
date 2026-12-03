#include "lfs_port.h"
#include "w25qxx_port.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t g_lfs_allow_format = 1;

static lfs_t           lfs;
static struct lfs_file file;
static bool            s_lfs_mounted = false;

/* 静态缓存，LittleFS 将直接使用，不再内部 malloc */
static uint8_t read_buf[256];
static uint8_t prog_buf[256];
static uint8_t lookahead_buf[16];
static uint8_t file_buf[256];

static const struct lfs_file_config file_cfg = {
    .buffer = file_buf,
};

/* ---------- 通用配置表 ---------- */
struct lfs_config cfg_W25QXX = {
    .read  = W25QXX_lfs_read,
    .prog  = W25QXX_lfs_prog,
    .erase = W25QXX_lfs_erase,
    .sync  = W25QXX_lfs_sync,

    .read_size        = 128,
    .prog_size        = 256,
    .block_size       = FLASH_BLOCK_SIZE,
    .block_count      = FLASH_BLOCK_COUNT,
    .cache_size       = 256,
    .read_buffer      = read_buf,
    .prog_buffer      = prog_buf,
    .lookahead_size   = 16,
    .lookahead_buffer = lookahead_buf,
    .block_cycles     = 100,
};

/* ---------- 底层接口 ---------- */
int W25QXX_lfs_read(const struct lfs_config *c, lfs_block_t block,
                    lfs_off_t off, void *buffer, lfs_size_t size)
{
    if (off + size > c->block_size) return LFS_ERR_INVAL;
    uint32_t addr = block * c->block_size + off;
    W25QXX_Read(&g_flash, (uint8_t *)buffer, addr, (uint16_t)size);
    return LFS_ERR_OK;
}

int W25QXX_lfs_prog(const struct lfs_config *c, lfs_block_t block,
                    lfs_off_t off, const void *buffer, lfs_size_t size)
{
    if (off + size > c->block_size) return LFS_ERR_INVAL;
    uint32_t addr = block * c->block_size + off;
    W25QXX_Result res = W25QXX_Write_NoCheck(&g_flash, (const uint8_t *)buffer, addr, (uint16_t)size);
    return (res == W25QXX_OK) ? LFS_ERR_OK : LFS_ERR_IO;
}

int W25QXX_lfs_erase(const struct lfs_config *c, lfs_block_t block)
{
    uint32_t addr = block * c->block_size;
    W25QXX_Result res = W25QXX_EraseSector(&g_flash, addr);
    return (res == W25QXX_OK) ? LFS_ERR_OK : LFS_ERR_IO;
}

int W25QXX_lfs_sync(const struct lfs_config *c)
{
    (void)c;
    return LFS_ERR_OK;
}

/*-----------------------------------------------------------
 *  LittleFS  product-level init
 *  return 0: success, neg: lfs error code
 *---------------------------------------------------------*/
int LFS_Init(void)
{
    int err;

    if (s_lfs_mounted) {
        return LFS_ERR_OK;
    }

    /* 若已检测到 W25QXX 容量，则按实际容量更新块数 */
    if (g_flash.capacity >= FLASH_BLOCK_SIZE) {
        cfg_W25QXX.block_count = g_flash.capacity / FLASH_BLOCK_SIZE;
    }

    /* ① first mount attempt */
    err = lfs_mount(&lfs, &cfg_W25QXX);
    if (err == LFS_ERR_OK) {
        s_lfs_mounted = true;
        printf("LittleFS mount OK\r\n");
        return 0;
    }

    printf("First mount fail %d, retry...\r\n", err);

    /* ② simple retry (CRC jitter, SPI noise) */
    err = lfs_mount(&lfs, &cfg_W25QXX);
    if (err == LFS_ERR_OK) {
        s_lfs_mounted = true;
        printf("Retry mount OK\r\n");
        return 0;
    }

    /* ③ need format? */
    if (!g_lfs_allow_format) {
        printf("Auto-format disabled, stop\r\n");
        return err;
    }

    err = lfs_format(&lfs, &cfg_W25QXX);
    if (err) {
        printf("Format fail %d\r\n", err);
        return err;
    }

    /* ④ mount again */
    err = lfs_mount(&lfs, &cfg_W25QXX);
    if (err) {
        printf("Mount still fail %d after format, HW damaged?\r\n", err);
        return err;
    }

    s_lfs_mounted = true;
    printf("LittleFS format + mount OK\r\n");
    return 0;
}

/*-----------------------------------------------------------
 *  Safe unmount (optional)
 *---------------------------------------------------------*/
int LFS_DeInit(void)
{
    if (!s_lfs_mounted) {
        return LFS_ERR_OK;
    }
    int err = lfs_unmount(&lfs);
    if (err) {
        printf("Unmount fail %d\r\n", err);
    } else {
        s_lfs_mounted = false;
        printf("LittleFS safely unmounted\r\n");
    }
    return err;
}

int LFS_Format(void)
{
    int err;
    if (s_lfs_mounted) {
        (void)lfs_unmount(&lfs);
        s_lfs_mounted = false;
    }
    if (g_flash.capacity >= FLASH_BLOCK_SIZE) {
        cfg_W25QXX.block_count = g_flash.capacity / FLASH_BLOCK_SIZE;
    }
    err = lfs_format(&lfs, &cfg_W25QXX);
    if (err != LFS_ERR_OK) {
        return err;
    }
    err = lfs_mount(&lfs, &cfg_W25QXX);
    if (err == LFS_ERR_OK) {
        s_lfs_mounted = true;
    }
    return err;
}

bool LFS_IsMounted(void)
{
    return s_lfs_mounted;
}

int32_t LFS_GetUsedBlocks(void)
{
    if (!s_lfs_mounted) return -1;
    return (int32_t)lfs_fs_size(&lfs);
}

uint32_t LFS_GetTotalBlocks(void)
{
    return cfg_W25QXX.block_count;
}

/*-----------------------------------------------------------
 *  Quick self-test: read/write fixed file
 *  return 0: pass
 *---------------------------------------------------------*/
int LFS_SelfTest(void)
{
    int err;
    const char *test_path = "/selftest.txt";
    const char *test_str  = "Hello LittleFS SelfTest\r\n";

    if (!s_lfs_mounted) return LFS_ERR_INVAL;

    /* write */
    err = lfs_file_opencfg(&lfs, &file, test_path,
                           LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &file_cfg);
    if (err) return err;
    lfs_ssize_t wr = lfs_file_write(&lfs, &file, test_str, strlen(test_str));
    lfs_file_close(&lfs, &file);
    if (wr < 0) return (int)wr;

    /* read */
    char buf[64] = {0};
    err = lfs_file_opencfg(&lfs, &file, test_path, LFS_O_RDONLY, &file_cfg);
    if (err) return err;
    lfs_ssize_t sz = lfs_file_read(&lfs, &file, buf, sizeof(buf) - 1);
    lfs_file_close(&lfs, &file);
    if (sz < 0) return (int)sz;

    if ((size_t)sz == strlen(test_str) && memcmp(buf, test_str, (size_t)sz) == 0) {
        printf("Self-test pass: %s", buf);
        return 0;
    }
    printf("Self-test data mismatch\r\n");
    return -1;
}

int LFS_WriteFile(const char *path, const void *data, uint32_t len)
{
    if (!s_lfs_mounted || path == NULL || (data == NULL && len > 0U)) {
        return LFS_ERR_INVAL;
    }
    int err = lfs_file_opencfg(&lfs, &file, path,
                               LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &file_cfg);
    if (err) return err;

    lfs_ssize_t wr = lfs_file_write(&lfs, &file, data, len);
    int close_err  = lfs_file_close(&lfs, &file);
    if (wr < 0) return (int)wr;
    if ((uint32_t)wr != len) return LFS_ERR_NOSPC;
    return close_err;
}

int LFS_ReadFile(const char *path, void *buf, uint32_t max_len, uint32_t *out_len)
{
    if (!s_lfs_mounted || path == NULL || buf == NULL || max_len == 0U) {
        return LFS_ERR_INVAL;
    }
    int err = lfs_file_opencfg(&lfs, &file, path, LFS_O_RDONLY, &file_cfg);
    if (err) return err;

    lfs_ssize_t rd = lfs_file_read(&lfs, &file, buf, max_len);
    int close_err  = lfs_file_close(&lfs, &file);
    if (rd < 0) return (int)rd;
    if (out_len != NULL) {
        *out_len = (uint32_t)rd;
    }
    return close_err;
}

void LFS_ListDir(const char *path)
{
    lfs_dir_t dir;
    struct lfs_info info;

    if (!s_lfs_mounted) return;
    if (lfs_dir_open(&lfs, &dir, path) != LFS_ERR_OK) {
        printf("\r\nOpen dir fail\r\n");
        return;
    }

    printf("\r\n--- Dir %s ---\r\n", path);
    while (1) {
        int err = lfs_dir_read(&lfs, &dir, &info);
        if (err <= 0) break;
        if (info.name[0] == 0) continue;

        /* 跳过 "." 和 ".." */
        if (info.name[0] == '.' &&
            (info.name[1] == '\0' || info.name[1] == '.')) {
            continue;
        }

        const char *type = (info.type == LFS_TYPE_DIR) ? "DIR " : "FILE";
        printf("%s  %s\r\n", type, info.name);
    }
    lfs_dir_close(&lfs, &dir);
}

int LFS_Delete(const char *path)
{
    if (!s_lfs_mounted) return LFS_ERR_INVAL;
    int err = lfs_remove(&lfs, path);
    if (err == LFS_ERR_OK) {
        printf("Deleted: %s\r\n", path);
    } else {
        printf("Delete fail %d:%s\r\n", err, path);
    }
    return err;
}

/*-----------------------------------------------------------
 *  User test entry (extend as needed)
 *---------------------------------------------------------*/
void LFS_Test(void)
{
    if (LFS_Init() != 0) {
        while (1);
    }

    if (LFS_SelfTest() != 0) {
        printf("Self-test fail, stop\r\n");
        while (1);
    }

    LFS_ListDir("/");
}

/* 一次性读取整个文件 适合小文件 ≤ 几十 KB */
int LFS_ReadWholeFile(const char *path, uint8_t **out_buf, uint32_t *out_len)
{
    if (!s_lfs_mounted) return LFS_ERR_INVAL;
    lfs_file_t f;
    int err = lfs_file_opencfg(&lfs, &f, path, LFS_O_RDONLY, &file_cfg);
    if (err) return err;

    lfs_soff_t len = lfs_file_size(&lfs, &f);
    if (len < 0) { lfs_file_close(&lfs, &f); return (int)len; }

    uint8_t *buf = malloc((size_t)len);
    if (!buf) { lfs_file_close(&lfs, &f); return LFS_ERR_NOMEM; }

    lfs_ssize_t rd = lfs_file_read(&lfs, &f, buf, (lfs_size_t)len);
    lfs_file_close(&lfs, &f);

    if (rd != len) { free(buf); return LFS_ERR_CORRUPT; }

    *out_buf = buf;
    *out_len = (uint32_t)len;
    return 0;
}

/*-----------------------------------------------------------
 *  循环读取任意文件并打印（固定栈缓存）
 *---------------------------------------------------------*/
int LFS_PrintFile(const char *path)
{
    char buf[CHUNK];
    lfs_file_t f;

    if (!s_lfs_mounted) return LFS_ERR_INVAL;
    int err = lfs_file_opencfg(&lfs, &f, path, LFS_O_RDONLY, &file_cfg);
    if (err) return err;

    printf("\r\n--- File %s ---\r\n", path);
    while (1) {
        lfs_ssize_t sz = lfs_file_read(&lfs, &f, buf, sizeof(buf));
        if (sz <= 0) break;
        printf("%.*s", (int)sz, buf);
    }
    printf("\r\n--- EOF ---\r\n");

    lfs_file_close(&lfs, &f);
    return 0;
}
