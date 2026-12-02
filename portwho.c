#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

typedef struct {
    int* items;
    size_t len;
    size_t cap;
} List;

List *list_create(size_t init_cap) {
    List *list = malloc(sizeof(List));

    list->items = malloc(sizeof(int) * init_cap);
    list->len = 0;
    list->cap = init_cap;


    return list;
}

void list_add(List *list, int item) {
    if (list->len == list->cap) {
        list->cap *= 2;
        list = realloc(list, list->cap);
    }
    list->items[list->len++] = item;
}

// Lo siento, Alberto del futuro
int main(int argc, char *argv[]) {
    FILE *file = fopen("/proc/net/tcp", "r");
    if (file == NULL) {
        perror("Couldn't open file");
        return EXIT_FAILURE;
    }

    List *list = list_create(8);

    char ch;

    int row = 0;

    while (ch != EOF) {

        char buf[512] = {0};
        int count = 0;

        ch = getc(file);

        if (ch == EOF) {
            break;
        }

        while ((ch != '\n') && (ch != EOF)) {
            buf[count++] = ch;
            ch = getc(file);
        }


        if (row == 0) {
            row++;
            continue;
        }


        row++;

        char *token = strtok(buf, " ");

        int column = 0;
        while (column <= 9) {
            if (column == 9) {
                list_add(list, atoi(token));
                break;
            }

            token = strtok(NULL, " ");
            column++;
        }
    }

    for (int i = 0; i < list->len; i++) {
        printf("%d\n", list->items[i]);
    }

    char buffer[256];
    char tmp_buffer[256];
    char inode[16];

    ssize_t len = readlink("/proc/3073/fd/93", buffer, sizeof(buffer) - 1);

    if (len != -1) {
        buffer[len] = '\0';
       printf("%s\n", buffer);
    }

    for (int i = 0; i < 6; i++) {
        tmp_buffer[i] = buffer[i];
    }
    tmp_buffer[6] = '\0';

    if (strcmp(tmp_buffer, "socket") == 0) {
        int start = 8;
        ch = buffer[start];
        int i = 0;
        while (ch != ']') {
            inode[i++] = ch;
            ch = buffer[start++];
        }
        inode[i] = '\0';
        

        printf("inode: %s\n", inode);
    }

    free(list);
    return EXIT_SUCCESS;
}
