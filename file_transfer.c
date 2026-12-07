
#include "common.h"
#include <sys/stat.h>

/* 파일 전송 */
int transfer_file(const char *path)
{
    FILE *fp;
    char *buffer;
    const char *name;
    char msg[BUF_SIZE];

    long size;

    fp = fopen(path, "rb");

    if (fp == NULL) {
        display_message(NOTICE, "파일 열기 실패");
        return -1;
    }

    /* 파일 크기 확인 */
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        display_message(NOTICE, "파일 크기 확인 실패");
        return -1;
    }

    size = ftell(fp);

    rewind(fp);

    if (size < 0 || size > MAX_FILE) {
        fclose(fp);

        display_message(NOTICE,
                        "10MB 이하 파일만 전송 가능합니다.");

        return -1;
    }

    buffer = malloc((size_t)size + 1);

    if (buffer == NULL) {
        fclose(fp);
        return -1;
    }

    /* 파일 데이터를 메모리로 읽기 */
    if (fread(buffer, 1, size, fp) != (size_t)size) {
        free(buffer);
        fclose(fp);

        display_message(NOTICE, "파일 읽기 실패");

        return -1;
    }

    fclose(fp);

    /* 경로를 제외한 파일 이름 */
    name = strrchr(path, '/');

    if (name == NULL)
        name = path;
    else
        name++;

    if (strlen(name) >= 256) {
        free(buffer);
        display_message(NOTICE, "파일 이름이 너무 깁니다.");
        return -1;
    }

    /* 서버로 파일 데이터 전송 */
    if (send_request(FILE_DATA, name,
                     buffer, (uint32_t)size) < 0) {

        free(buffer);
        return -1;
    }

    snprintf(msg, sizeof(msg),
             "[파일 송신] 서버에 %s (%ld bytes) 전송",
             name, size);

    display_message(NOTICE, msg);

    free(buffer);

    return 0;
}

/* 수신 파일 저장 */
void save_file(const char *filename,
               const char *data, int size)
{
    FILE *fp;
    char path[1024];
    char final_path[1024];

    const char *name;

    /* 디렉터리 경로 제거 */
    name = strrchr(filename, '/');

    if (name == NULL)
        name = filename;
    else
        name++;

    if (strlen(name) == 0 ||
        strcmp(name, ".") == 0 ||
        strcmp(name, "..") == 0) {

        display_message(NOTICE, "잘못된 파일 이름입니다.");
        return;
    }

    /* 다운로드 폴더 생성 */
    if (mkdir("downloads", 0755) < 0 &&
        errno != EEXIST) {

        display_message(NOTICE, "다운로드 폴더 생성 실패");
        return;
    }

    snprintf(path, sizeof(path), "downloads/XXXXXX");

    int fd = mkstemp(path);

    if (fd < 0) {
        display_message(NOTICE, "파일 생성 실패");
        return;
    }

    fp = fdopen(fd, "wb");

    if (fp == NULL) {
        close(fd);
        unlink(path);

        display_message(NOTICE, "파일 저장 실패");

        return;
    }

    /* 수신한 데이터를 파일에 저장 */
    size_t written = fwrite(data, 1, size, fp);
    int result = fclose(fp);

    if (written != (size_t)size || result != 0) {
        unlink(path);

        display_message(NOTICE, "파일 쓰기 실패");

        return;
    }

    /* 기존 파일을 덮어쓰지 않도록 이름 설정 */
    snprintf(final_path, sizeof(final_path),
             "%s_%s", path, name);

    if (link(path, final_path) == 0) {
        unlink(path);

        snprintf(path, sizeof(path), "%s", final_path);
    }

    display_received_file(name, path, size);
}
