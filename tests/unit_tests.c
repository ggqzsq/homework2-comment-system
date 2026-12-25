/*
 * 评论系统单元测试
 *
 * 直接包含被测试的源文件，并通过 COMMENT_SYSTEM_TEST 跳过交互式 main，
 * 这样可以在不修改生产代码接口的前提下测试所有核心函数。
 */

#define COMMENT_SYSTEM_TEST
#include "../comments/comment_system.c"

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(condition)                                                     \
    do {                                                                     \
        g_checks++;                                                          \
        if (!(condition)) {                                                  \
            g_failures++;                                                    \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);      \
        }                                                                    \
    } while (0)

static int g_visitOrder[64];
static int g_visitCount = 0;

static void recordVisit(CommentNode *node)
{
    if (g_visitCount < 64) {
        g_visitOrder[g_visitCount] = node->id;
    }
    g_visitCount++;
}

static void testCreateNode(void)
{
    char longContent[700];
    char longAuthor[120];
    CommentNode *node;

    printf("\n[testCreateNode]\n");
    node = createCommentNode(7, "hello world", "alice");
    CHECK(node != NULL);
    if (node != NULL) {
        CHECK(node->id == 7);
        CHECK(strcmp(node->content, "hello world") == 0);
        CHECK(strcmp(node->author, "alice") == 0);
        CHECK(node->likeCount == 0);
        CHECK(node->timestamp > 0);
        CHECK(node->parent == NULL);
        CHECK(node->children == NULL);
        CHECK(node->childCount == 0);
        CHECK(node->childCapacity == 0);
        CHECK(node->depth == 0);
        deleteComment(node);
    }

    memset(longContent, 'x', sizeof(longContent) - 1);
    longContent[sizeof(longContent) - 1] = '\0';
    memset(longAuthor, 'y', sizeof(longAuthor) - 1);
    longAuthor[sizeof(longAuthor) - 1] = '\0';
    node = createCommentNode(8, longContent, longAuthor);
    CHECK(node != NULL);
    if (node != NULL) {
        CHECK(strlen(node->content) == MAX_CONTENT_LEN - 1);
        CHECK(strlen(node->author) == MAX_AUTHOR_LEN - 1);
        CHECK(node->content[MAX_CONTENT_LEN - 1] == '\0');
        CHECK(node->author[MAX_AUTHOR_LEN - 1] == '\0');
        deleteComment(node);
    }
}

static void testAddRoots(void)
{
    CommentSystem system;
    CommentNode *roots[6];
    int i;

    printf("\n[testAddRoots]\n");
    initCommentSystem(&system);
    CHECK(system.rootComments == NULL);
    CHECK(system.rootCount == 0);
    CHECK(system.rootCapacity == 0);
    CHECK(system.nextId == 1);

    for (i = 0; i < 6; i++) {
        roots[i] = createCommentNode(i + 1, "主评论", "作者");
        CHECK(roots[i] != NULL);
        if (roots[i] != NULL) {
            CHECK(addRootComment(&system, roots[i]) == 1);
            CHECK(roots[i]->parent == NULL);
            CHECK(roots[i]->depth == 0);
            CHECK(system.rootCount == i + 1);
        }
    }
    CHECK(system.rootCount == 6);
    CHECK(system.rootCapacity >= 6);
    for (i = 0; i < 6; i++) {
        CHECK(system.rootComments[i] == roots[i]);
    }

    /* 同一节点不能被重复加入主评论数组。 */
    CHECK(addRootComment(&system, roots[0]) == 0);
    CHECK(system.rootCount == 6);

    freeCommentSystem(&system);
    CHECK(system.rootComments == NULL);
    CHECK(system.rootCount == 0);
    CHECK(system.rootCapacity == 0);
}

static void testRepliesAndDepthLimit(void)
{
    CommentSystem system;
    CommentNode *root;
    CommentNode *children[6];
    CommentNode *d1;
    CommentNode *d2;
    CommentNode *d3;
    CommentNode *tooDeep;
    int i;

    printf("\n[testRepliesAndDepthLimit]\n");
    initCommentSystem(&system);
    root = createCommentNode(1, "根评论", "root");
    CHECK(root != NULL);
    CHECK(addRootComment(&system, root) == 1);

    for (i = 0; i < 6; i++) {
        children[i] = createCommentNode(10 + i, "回复", "reply");
        CHECK(children[i] != NULL);
        CHECK(addReply(root, children[i]) == 1);
        CHECK(children[i]->parent == root);
        CHECK(children[i]->depth == 1);
        CHECK(root->childCount == i + 1);
    }
    CHECK(root->childCapacity >= 6);

    d1 = createCommentNode(100, "第一层", "a");
    d2 = createCommentNode(101, "第二层", "b");
    d3 = createCommentNode(102, "第三层", "c");
    tooDeep = createCommentNode(103, "第四层", "d");
    CHECK(d1 != NULL && d2 != NULL && d3 != NULL && tooDeep != NULL);
    CHECK(addReply(root, d1) == 1);
    CHECK(d1->depth == 1);
    CHECK(addReply(d1, d2) == 1);
    CHECK(d2->depth == 2);
    CHECK(addReply(d2, d3) == 1);
    CHECK(d3->depth == 3);
    CHECK(addReply(d3, tooDeep) == 0);
    CHECK(d3->childCount == 0);
    CHECK(tooDeep->parent == NULL);
    CHECK(tooDeep->depth == 0);
    deleteComment(tooDeep);

    /* 已挂接的节点不能重复挂接，也不能通过挂接自己形成环。 */
    CHECK(addReply(root, d1) == 0);
    CHECK(addReply(d1, root) == 0);
    CHECK(root->parent == NULL);
    CHECK(d1->parent == root);

    CHECK(countAllComments(root) == 10);
    CHECK(getTreeDepth(root) == 4);
    CHECK(d3->depth == MAX_DEPTH);

    freeCommentSystem(&system);
}

static void testSearchStatisticsAndPostorder(void)
{
    CommentSystem system;
    CommentNode *r1;
    CommentNode *r2;
    CommentNode *a;
    CommentNode *b;
    CommentNode *c;
    CommentNode *d;
    CommentNode *results[10];
    int count = 0;
    int i;

    printf("\n[testSearchStatisticsAndPostorder]\n");
    initCommentSystem(&system);
    r1 = createCommentNode(1, "r1", "alice");
    r2 = createCommentNode(2, "r2", "carol");
    a = createCommentNode(3, "a", "bob");
    b = createCommentNode(4, "b", "alice");
    c = createCommentNode(5, "c", "alice");
    d = createCommentNode(6, "d", "alice");
    CHECK(addRootComment(&system, r1) == 1);
    CHECK(addRootComment(&system, r2) == 1);
    CHECK(addReply(r1, a) == 1);
    CHECK(addReply(r1, b) == 1);
    CHECK(addReply(a, c) == 1);
    CHECK(addReply(r2, d) == 1);

    CHECK(countAllComments(r1) == 4);
    CHECK(countAllComments(r2) == 2);
    CHECK(countAllComments(NULL) == 0);
    CHECK(countTotalComments(&system) == 6);
    CHECK(getTreeDepth(r1) == 3);
    CHECK(getTreeDepth(r2) == 2);
    CHECK(getTreeDepth(c) == 1);
    CHECK(getTreeDepth(NULL) == 0);

    CHECK(findCommentById(r1, 5) == c);
    CHECK(findCommentById(r1, 99) == NULL);
    CHECK(findCommentInSystem(&system, 6) == d);
    CHECK(findCommentInSystem(&system, 99) == NULL);
    CHECK(findCommentInSystem(NULL, 1) == NULL);

    for (i = 0; i < system.rootCount; i++) {
        findCommentsByAuthor(system.rootComments[i], "alice",
                             results, &count, 10);
    }
    CHECK(count == 4);
    CHECK(results[0] == r1);
    CHECK(results[1] == c);
    CHECK(results[2] == b);
    CHECK(results[3] == d);

    count = 0;
    findCommentsByAuthor(r1, "alice", results, &count, 2);
    CHECK(count == 2);
    CHECK(results[0] == r1);
    CHECK(results[1] == c);

    count = 0;
    findCommentsByAuthor(r1, "nobody", results, &count, 10);
    CHECK(count == 0);

    likeComment(r1);
    CHECK(r1->likeCount == 1);
    likeComment(r1);
    CHECK(r1->likeCount == 2);
    likeComment(NULL);

    g_visitCount = 0;
    postOrderTraverse(r1, recordVisit);
    CHECK(g_visitCount == 4);
    CHECK(g_visitOrder[0] == 5);
    CHECK(g_visitOrder[1] == 3);
    CHECK(g_visitOrder[2] == 4);
    CHECK(g_visitOrder[3] == 1);

    displayAllComments(&system);
    freeCommentSystem(&system);
}

static void testRemoveFromParent(void)
{
    CommentSystem system;
    CommentNode *r;
    CommentNode *a;
    CommentNode *c;

    printf("\n[testRemoveFromParent]\n");
    initCommentSystem(&system);
    r = createCommentNode(1, "r", "alice");
    a = createCommentNode(2, "a", "bob");
    c = createCommentNode(3, "c", "carol");
    CHECK(addRootComment(&system, r) == 1);
    CHECK(addReply(r, a) == 1);
    CHECK(addReply(a, c) == 1);
    CHECK(c->depth == 2);

    removeFromParent(a, c);
    CHECK(a->childCount == 0);
    CHECK(c->parent == NULL);
    CHECK(c->depth == 0);
    CHECK(findCommentInSystem(&system, 3) == NULL);
    CHECK(countTotalComments(&system) == 2);

    /* 被摘下的子树可以独立释放；重新挂接也合法。 */
    CHECK(addReply(r, c) == 1);
    CHECK(c->parent == r);
    CHECK(c->depth == 1);
    CHECK(countTotalComments(&system) == 3);

    deleteComment(c);
    CHECK(r->childCount == 1);
    CHECK(a->childCount == 0);

    freeCommentSystem(&system);
}

static void testDeleteCascade(void)
{
    CommentSystem system;
    CommentNode *r1;
    CommentNode *r2;
    CommentNode *a;
    CommentNode *b;
    CommentNode *c;
    CommentNode *d;

    printf("\n[testDeleteCascade]\n");
    initCommentSystem(&system);
    r1 = createCommentNode(1, "r1", "alice");
    r2 = createCommentNode(2, "r2", "carol");
    a = createCommentNode(3, "a", "bob");
    b = createCommentNode(4, "b", "alice");
    c = createCommentNode(5, "c", "alice");
    d = createCommentNode(6, "d", "alice");
    CHECK(addRootComment(&system, r1) == 1);
    CHECK(addRootComment(&system, r2) == 1);
    CHECK(addReply(r1, a) == 1);
    CHECK(addReply(r1, b) == 1);
    CHECK(addReply(a, c) == 1);
    CHECK(addReply(r2, d) == 1);

    /* 删除叶子节点 */
    CHECK(deleteCommentFromSystem(&system, 4) == 1);
    CHECK(findCommentInSystem(&system, 4) == NULL);
    CHECK(r1->childCount == 1);
    CHECK(countTotalComments(&system) == 5);
    CHECK(system.rootCount == 2);

    /* 删除带子树的非主评论，应该级联删除 c */
    CHECK(deleteCommentFromSystem(&system, 3) == 1);
    CHECK(findCommentInSystem(&system, 3) == NULL);
    CHECK(findCommentInSystem(&system, 5) == NULL);
    CHECK(findCommentInSystem(&system, 1) == r1);
    CHECK(r1->childCount == 0);
    CHECK(countAllComments(r1) == 1);
    CHECK(countTotalComments(&system) == 3);
    CHECK(system.rootCount == 2);

    /* 删除主评论，应从 rootComments 中移除并级联删除其 d */
    CHECK(deleteCommentFromSystem(&system, 1) == 1);
    CHECK(system.rootCount == 1);
    CHECK(system.rootComments[0] == r2);
    CHECK(findCommentInSystem(&system, 1) == NULL);
    CHECK(countTotalComments(&system) == 2);

    CHECK(deleteCommentFromSystem(&system, 2) == 1);
    CHECK(system.rootCount == 0);
    CHECK(countTotalComments(&system) == 0);
    CHECK(findCommentInSystem(&system, 6) == NULL);

    CHECK(deleteCommentFromSystem(&system, 999) == 0);
    CHECK(deleteCommentFromSystem(&system, 4) == 0);
    CHECK(deleteCommentFromSystem(NULL, 1) == 0);
    deleteComment(NULL);

    displayAllComments(&system);
    CHECK(countTotalComments(&system) == 0);
    freeCommentSystem(&system);
    freeCommentSystem(NULL);
}

int main(void)
{
    testCreateNode();
    testAddRoots();
    testRepliesAndDepthLimit();
    testSearchStatisticsAndPostorder();
    testRemoveFromParent();
    testDeleteCascade();

    printf("\nUnit test checks: %d, failures: %d\n", g_checks, g_failures);
    if (g_failures == 0) {
        printf("All unit tests passed.\n");
        return 0;
    }
    return 1;
}
