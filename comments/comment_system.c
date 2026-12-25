#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_CONTENT_LEN 512
#define MAX_AUTHOR_LEN 64
#define MAX_DEPTH 3
#define INIT_CHILDREN_CAPACITY 4

typedef struct CommentNode {
    int id;
    char content[MAX_CONTENT_LEN];
    char author[MAX_AUTHOR_LEN];
    time_t timestamp;
    int likeCount;

    struct CommentNode *parent;
    struct CommentNode **children;
    int childCount;
    int childCapacity;
    int depth;
} CommentNode;

typedef struct {
    CommentNode **rootComments;
    int rootCount;
    int rootCapacity;
    int nextId;
} CommentSystem;

CommentNode *createCommentNode(int id, const char *content, const char *author);
void initCommentSystem(CommentSystem *system);
int addRootComment(CommentSystem *system, CommentNode *comment);
int addReply(CommentNode *parent, CommentNode *reply);
void displayComment(CommentNode *node, int indent);
void postOrderTraverse(CommentNode *node, void (*visit)(CommentNode *));
void displayAllComments(CommentSystem *system);
CommentNode *findCommentById(CommentNode *root, int id);
CommentNode *findCommentInSystem(CommentSystem *system, int id);
void findCommentsByAuthor(CommentNode *root, const char *author,
                          CommentNode **results, int *count, int maxResults);
void removeFromParent(CommentNode *parent, CommentNode *child);
void deleteComment(CommentNode *node);
int deleteCommentFromSystem(CommentSystem *system, int id);
int countAllComments(CommentNode *root);
int countTotalComments(CommentSystem *system);
int getTreeDepth(CommentNode *root);
void likeComment(CommentNode *comment);
void inputCommentInfo(char *content, char *author);
void showMainMenu(void);
void showSearchMenu(void);
void freeCommentSystem(CommentSystem *system);

static void copyString(char *dest, int capacity, const char *source)
{
    if (dest == NULL || capacity <= 0) {
        return;
    }
    if (source == NULL) {
        source = "";
    }
    strncpy(dest, source, (size_t)capacity - 1);
    dest[capacity - 1] = '\0';
}

static int readInputLine(char *buffer, size_t size, int *tooLong)
{
    size_t length;
    int ch;
    int complete;

    if (buffer == NULL || size == 0) {
        return 0;
    }
    buffer[0] = '\0';
    if (tooLong != NULL) {
        *tooLong = 0;
    }

    if (fgets(buffer, (int)size, stdin) == NULL) {
        return 0;
    }

    length = strlen(buffer);
    if (length == 0) {
        return 1;
    }

    complete = (buffer[length - 1] == '\n' || buffer[length - 1] == '\r');
    while (length > 0 &&
           (buffer[length - 1] == '\n' || buffer[length - 1] == '\r')) {
        buffer[--length] = '\0';
    }
    if (complete) {
        return 1;
    }

    ch = getchar();
    if (ch == EOF) {
        return 1;
    }
    if (tooLong != NULL) {
        *tooLong = 1;
    }
    while (ch != EOF && ch != '\n') {
        ch = getchar();
    }
    return 1;
}

#ifndef COMMENT_SYSTEM_TEST

static int readIntLine(int *value)
{
    char line[128];
    char *end;
    long number;
    int tooLong = 0;

    if (value == NULL) {
        return -1;
    }
    if (!readInputLine(line, sizeof(line), &tooLong)) {
        return 0;
    }
    if (tooLong || line[0] == '\0') {
        return -1;
    }

    errno = 0;
    number = strtol(line, &end, 10);
    if (end == line) {
        return -1;
    }
    while (*end == ' ' || *end == '\t') {
        end++;
    }
    if (*end != '\0' || errno == ERANGE || number < INT_MIN || number > INT_MAX) {
        return -1;
    }

    *value = (int)number;
    return 1;
}
#endif

static void printCommentLine(const CommentNode *node, int indent)
{
    int i;

    if (node == NULL) {
        return;
    }
    for (i = 0; i < indent; i++) {
        printf("  ");
    }
    printf("[%s] %s (点赞: %d, ID: %d)\n",
           node->author, node->content, node->likeCount, node->id);
}

static void adjustSubtreeDepth(CommentNode *node, int delta)
{
    int i;

    if (node == NULL) {
        return;
    }
    node->depth += delta;
    for (i = 0; i < node->childCount; i++) {
        adjustSubtreeDepth(node->children[i], delta);
    }
}

CommentNode *createCommentNode(int id, const char *content, const char *author)
{
    CommentNode *node = (CommentNode *)malloc(sizeof(CommentNode));
    if (node == NULL) {
        printf("内存分配失败！\n");
        return NULL;
    }

    memset(node, 0, sizeof(CommentNode));
    node->id = id;
    copyString(node->content, MAX_CONTENT_LEN, content);
    copyString(node->author, MAX_AUTHOR_LEN, author);
    node->timestamp = time(NULL);
    node->likeCount = 0;
    node->parent = NULL;
    node->children = NULL;
    node->childCount = 0;
    node->childCapacity = 0;
    node->depth = 0;
    return node;
}

void initCommentSystem(CommentSystem *system)
{
    if (system == NULL) {
        return;
    }
    system->rootComments = NULL;
    system->rootCount = 0;
    system->rootCapacity = 0;
    system->nextId = 1;
}

int addRootComment(CommentSystem *system, CommentNode *comment)
{
    int newCapacity;
    int i;
    CommentNode **newRoots;

    if (system == NULL || comment == NULL) {
        return 0;
    }
    if (comment->parent != NULL) {
        printf("该评论已经属于其他父节点，不能作为主评论添加！\n");
        return 0;
    }
    for (i = 0; i < system->rootCount; i++) {
        if (system->rootComments[i] == comment) {
            printf("该主评论已经存在，不能重复添加！\n");
            return 0;
        }
    }

    if (system->rootCount >= system->rootCapacity) {
        newCapacity = (system->rootCapacity == 0)
                          ? INIT_CHILDREN_CAPACITY
                          : system->rootCapacity * 2;
        newRoots = (CommentNode **)realloc(
            system->rootComments,
            (size_t)newCapacity * sizeof(CommentNode *));
        if (newRoots == NULL) {
            printf("内存扩展失败！\n");
            return 0;
        }
        system->rootComments = newRoots;
        system->rootCapacity = newCapacity;
    }

    comment->parent = NULL;
    comment->depth = 0;
    system->rootComments[system->rootCount] = comment;
    system->rootCount++;
    printf("主评论添加成功！\n");
    return 1;
}

int addReply(CommentNode *parent, CommentNode *reply)
{
    int newCapacity;
    CommentNode **newChildren;
    CommentNode *ancestor;

    if (parent == NULL || reply == NULL) {
        return 0;
    }
    if (parent->depth >= MAX_DEPTH) {
        printf("超过最大嵌套深度（%d层）！无法添加回复。\n", MAX_DEPTH);
        return 0;
    }
    if (reply->parent != NULL) {
        printf("该回复已经属于其他父评论，不能重复添加！\n");
        return 0;
    }
    for (ancestor = parent; ancestor != NULL; ancestor = ancestor->parent) {
        if (ancestor == reply) {
            printf("不能把评论添加为自己的后代！\n");
            return 0;
        }
    }

    if (parent->childCount >= parent->childCapacity) {
        newCapacity = (parent->childCapacity == 0)
                          ? INIT_CHILDREN_CAPACITY
                          : parent->childCapacity * 2;
        newChildren = (CommentNode **)realloc(
            parent->children,
            (size_t)newCapacity * sizeof(CommentNode *));
        if (newChildren == NULL) {
            printf("内存扩展失败！\n");
            return 0;
        }
        parent->children = newChildren;
        parent->childCapacity = newCapacity;
    }

    parent->children[parent->childCount] = reply;
    reply->parent = parent;
    reply->depth = parent->depth + 1;
    parent->childCount++;

    printf("回复添加成功！\n");
    return 1;
}

void freeCommentSystem(CommentSystem *system)
{
    int i;

    if (system == NULL) {
        return;
    }
    for (i = 0; i < system->rootCount; i++) {
        deleteComment(system->rootComments[i]);
    }
    free(system->rootComments);
    system->rootComments = NULL;
    system->rootCount = 0;
    system->rootCapacity = 0;
    system->nextId = 0;
}

void displayComment(CommentNode *node, int indent)
{
    int i;

    if (node == NULL) {
        return;
    }
    printCommentLine(node, indent);
    for (i = 0; i < node->childCount; i++) {
        displayComment(node->children[i], indent + 1);
    }
}

void postOrderTraverse(CommentNode *node, void (*visit)(CommentNode *))
{
    int i;

    if (node == NULL || visit == NULL) {
        return;
    }
    for (i = 0; i < node->childCount; i++) {
        postOrderTraverse(node->children[i], visit);
    }
    visit(node);
}

void displayAllComments(CommentSystem *system)
{
    int i;

    if (system == NULL) {
        return;
    }
    if (system->rootCount == 0) {
        printf("暂无评论！\n");
        return;
    }

    printf("\n========== 评论列表 ==========\n");
    for (i = 0; i < system->rootCount; i++) {
        printf("\n--- 主评论 %d ---\n", i + 1);
        displayComment(system->rootComments[i], 0);
    }
    printf("\n==============================\n\n");
}

CommentNode *findCommentById(CommentNode *root, int id)
{
    int i;

    if (root == NULL) {
        return NULL;
    }
    if (root->id == id) {
        return root;
    }
    for (i = 0; i < root->childCount; i++) {
        CommentNode *found = findCommentById(root->children[i], id);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

CommentNode *findCommentInSystem(CommentSystem *system, int id)
{
    int i;

    if (system == NULL) {
        return NULL;
    }
    for (i = 0; i < system->rootCount; i++) {
        CommentNode *found = findCommentById(system->rootComments[i], id);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

void findCommentsByAuthor(CommentNode *root, const char *author,
                          CommentNode **results, int *count, int maxResults)
{
    int i;

    if (root == NULL || author == NULL || results == NULL || count == NULL ||
        maxResults <= 0 || *count >= maxResults) {
        return;
    }
    if (strcmp(root->author, author) == 0) {
        results[*count] = root;
        (*count)++;
    }
    for (i = 0; i < root->childCount; i++) {
        findCommentsByAuthor(root->children[i], author, results, count, maxResults);
    }
}

void removeFromParent(CommentNode *parent, CommentNode *child)
{
    int index = -1;
    int i;
    int oldDepth;

    if (parent == NULL || child == NULL) {
        return;
    }
    for (i = 0; i < parent->childCount; i++) {
        if (parent->children[i] == child) {
            index = i;
            break;
        }
    }
    if (index == -1) {
        printf("未找到子节点！\n");
        return;
    }

    for (i = index; i < parent->childCount - 1; i++) {
        parent->children[i] = parent->children[i + 1];
    }
    parent->childCount--;

    oldDepth = child->depth;
    child->parent = NULL;
    if (oldDepth != 0) {
        adjustSubtreeDepth(child, -oldDepth);
    }
}

void deleteComment(CommentNode *node)
{
    if (node == NULL) {
        return;
    }
    if (node->parent != NULL) {
        removeFromParent(node->parent, node);
    }

    while (node->childCount > 0) {
        CommentNode *child = node->children[node->childCount - 1];
        deleteComment(child);
    }

    free(node->children);
    node->children = NULL;
    free(node);
}

int deleteCommentFromSystem(CommentSystem *system, int id)
{
    CommentNode *target;
    int i;
    int j;
    int index = -1;

    if (system == NULL) {
        return 0;
    }
    target = findCommentInSystem(system, id);
    if (target == NULL) {
        printf("未找到ID为 %d 的评论！\n", id);
        return 0;
    }

    if (target->parent == NULL) {
        for (i = 0; i < system->rootCount; i++) {
            if (system->rootComments[i] == target) {
                index = i;
                break;
            }
        }
        if (index == -1) {
            printf("主评论数组中未找到该评论！\n");
            return 0;
        }
        for (j = index; j < system->rootCount - 1; j++) {
            system->rootComments[j] = system->rootComments[j + 1];
        }
        system->rootCount--;
    }

    deleteComment(target);
    printf("评论 %d 及其所有回复已删除！\n", id);
    return 1;
}

int countAllComments(CommentNode *root)
{
    int count = 1;
    int i;

    if (root == NULL) {
        return 0;
    }
    for (i = 0; i < root->childCount; i++) {
        count += countAllComments(root->children[i]);
    }
    return count;
}

int countTotalComments(CommentSystem *system)
{
    int total = 0;
    int i;

    if (system == NULL) {
        return 0;
    }
    for (i = 0; i < system->rootCount; i++) {
        total += countAllComments(system->rootComments[i]);
    }
    return total;
}

int getTreeDepth(CommentNode *root)
{
    int maxChildDepth = 0;
    int i;

    if (root == NULL) {
        return 0;
    }
    for (i = 0; i < root->childCount; i++) {
        int childDepth = getTreeDepth(root->children[i]);
        if (childDepth > maxChildDepth) {
            maxChildDepth = childDepth;
        }
    }
    return 1 + maxChildDepth;
}

void likeComment(CommentNode *comment)
{
    if (comment == NULL) {
        printf("评论不存在！\n");
        return;
    }
    comment->likeCount++;
    printf("评论 %d 点赞成功！当前点赞数：%d\n", comment->id, comment->likeCount);
}

void inputCommentInfo(char *content, char *author)
{
    int tooLong = 0;

    if (content == NULL || author == NULL) {
        return;
    }
    content[0] = '\0';
    author[0] = '\0';

    for (;;) {
        printf("请输入评论内容：");
        if (!readInputLine(content, MAX_CONTENT_LEN, &tooLong)) {
            content[0] = '\0';
            return;
        }
        if (tooLong) {
            printf("评论内容过长，请重新输入！\n");
            continue;
        }
        if (content[0] == '\0') {
            printf("评论内容不能为空，请重新输入！\n");
            continue;
        }
        break;
    }

    for (;;) {
        printf("请输入作者名称：");
        if (!readInputLine(author, MAX_AUTHOR_LEN, &tooLong)) {
            author[0] = '\0';
            return;
        }
        if (tooLong) {
            printf("作者名称过长，请重新输入！\n");
            continue;
        }
        if (author[0] == '\0') {
            printf("作者名称不能为空，请重新输入！\n");
            continue;
        }
        break;
    }
}

void showMainMenu(void)
{
    printf("\n========== 评论系统 ==========\n");
    printf("1. 添加主评论\n");
    printf("2. 添加回复\n");
    printf("3. 显示所有评论\n");
    printf("4. 查找评论\n");
    printf("5. 删除评论\n");
    printf("6. 点赞评论\n");
    printf("7. 统计信息\n");
    printf("0. 退出程序\n");
    printf("================================\n");
    printf("请选择操作：");
}

void showSearchMenu(void)
{
    printf("\n========== 查找评论 ==========\n");
    printf("1. 根据ID查找\n");
    printf("2. 根据作者查找\n");
    printf("0. 返回主菜单\n");
    printf("================================\n");
    printf("请选择操作：");
}

#ifndef COMMENT_SYSTEM_TEST

static void searchByAuthor(CommentSystem *system, const char *author)
{
    int total = countTotalComments(system);
    CommentNode **results = NULL;
    int count = 0;
    int i;

    if (total > 0) {
        results = (CommentNode **)malloc((size_t)total * sizeof(CommentNode *));
        if (results == NULL) {
            printf("内存分配失败！\n");
            return;
        }
    }

    for (i = 0; i < system->rootCount; i++) {
        findCommentsByAuthor(system->rootComments[i], author, results, &count, total);
    }

    printf("\n%s 的所有评论：\n", author);
    if (count == 0) {
        printf("未找到作者为 %s 的评论！\n", author);
    } else {
        for (i = 0; i < count; i++) {
            printCommentLine(results[i], results[i]->depth);
        }
    }
    free(results);
}

static void searchMenuLoop(CommentSystem *system)
{
    int subChoice;
    for (;;) {
        int status;
        showSearchMenu();
        status = readIntLine(&subChoice);
        if (status == 0) {
            return;
        }
        if (status < 0) {
            printf("无效的选择，请重新输入！\n");
            continue;
        }

        switch (subChoice) {
            case 1: {
                int commentId;
                CommentNode *found;
                printf("请输入评论ID：");
                status = readIntLine(&commentId);
                if (status == 0) {
                    return;
                }
                if (status < 0) {
                    printf("输入无效，请输入一个整数！\n");
                    break;
                }
                found = findCommentInSystem(system, commentId);
                if (found != NULL) {
                    printf("\n找到评论：\n");
                    displayComment(found, 0);
                    printf("\n");
                } else {
                    printf("未找到ID为 %d 的评论！\n", commentId);
                }
                break;
            }
            case 2: {
                char author[MAX_AUTHOR_LEN];
                int tooLong = 0;
                printf("请输入作者名称：");
                if (!readInputLine(author, sizeof(author), &tooLong)) {
                    return;
                }
                if (tooLong) {
                    printf("作者名称过长，请重新输入！\n");
                    break;
                }
                if (author[0] == '\0') {
                    printf("作者名称不能为空！\n");
                    break;
                }
                searchByAuthor(system, author);
                break;
            }
            case 0:
                return;
            default:
                printf("无效的选择，请重新输入！\n");
                break;
        }
    }
}

int main(void)
{
    CommentSystem system;
    int choice;
    int running = 1;
    char content[MAX_CONTENT_LEN];
    char author[MAX_AUTHOR_LEN];

    initCommentSystem(&system);
    printf("欢迎使用评论系统！\n");

    while (running) {
        int status;
        showMainMenu();
        status = readIntLine(&choice);
        if (status == 0) {
            printf("\n");
            break;
        }
        if (status < 0) {
            printf("无效的选择，请重新输入！\n");
            continue;
        }

        switch (choice) {
            case 1: {
                CommentNode *newComment;
                inputCommentInfo(content, author);
                if (content[0] == '\0' || author[0] == '\0') {
                    running = 0;
                    break;
                }
                newComment = createCommentNode(system.nextId, content, author);
                if (newComment == NULL) {
                    break;
                }
                if (addRootComment(&system, newComment)) {
                    system.nextId++;
                } else {
                    deleteComment(newComment);
                }
                break;
            }
            case 2: {
                int parentId;
                CommentNode *parent;
                CommentNode *newReply;

                printf("请输入父评论ID：");
                status = readIntLine(&parentId);
                if (status == 0) {
                    running = 0;
                    break;
                }
                if (status < 0) {
                    printf("输入无效，请输入一个整数！\n");
                    break;
                }
                parent = findCommentInSystem(&system, parentId);
                if (parent == NULL) {
                    printf("未找到ID为 %d 的评论！\n", parentId);
                    break;
                }
                inputCommentInfo(content, author);
                if (content[0] == '\0' || author[0] == '\0') {
                    running = 0;
                    break;
                }
                newReply = createCommentNode(system.nextId, content, author);
                if (newReply == NULL) {
                    break;
                }
                if (addReply(parent, newReply)) {
                    system.nextId++;
                } else {

                    deleteComment(newReply);
                }
                break;
            }
            case 3:
                displayAllComments(&system);
                break;
            case 4:
                searchMenuLoop(&system);
                break;
            case 5: {
                int commentId;
                printf("请输入要删除的评论ID：");
                status = readIntLine(&commentId);
                if (status == 0) {
                    running = 0;
                    break;
                }
                if (status < 0) {
                    printf("输入无效，请输入一个整数！\n");
                    break;
                }
                deleteCommentFromSystem(&system, commentId);
                break;
            }
            case 6: {
                int commentId;
                CommentNode *target;
                printf("请输入要点赞的评论ID：");
                status = readIntLine(&commentId);
                if (status == 0) {
                    running = 0;
                    break;
                }
                if (status < 0) {
                    printf("输入无效，请输入一个整数！\n");
                    break;
                }
                target = findCommentInSystem(&system, commentId);
                if (target != NULL) {
                    likeComment(target);
                } else {
                    printf("未找到ID为 %d 的评论！\n", commentId);
                }
                break;
            }
            case 7: {
                int total = countTotalComments(&system);
                printf("\n========== 统计信息 ==========\n");
                printf("主评论数量：%d\n", system.rootCount);
                printf("总评论数量：%d\n", total);
                if (system.rootCount > 0) {
                    printf("平均每主评论回复数：%.2f\n",
                           (double)(total - system.rootCount) / system.rootCount);
                } else {
                    printf("平均每主评论回复数：0.00\n");
                }
                printf("==============================\n\n");
                break;
            }
            case 0:
                printf("感谢使用，再见！\n");
                running = 0;
                break;
            default:
                printf("无效的选择，请重新输入！\n");
                break;
        }
    }

    freeCommentSystem(&system);
    return 0;
}

#endif
