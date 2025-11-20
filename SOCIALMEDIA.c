#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

#define MAX_POSTS 1000
#define USER_TABLE_SIZE 101
#define MAX_USERNAME_LEN 32
#define MAX_CONTENT_LEN 128
#define HEAP_CAPACITY 1000

// ---------- Structures ----------
typedef struct Post {
    int id;
    int authorUserId;
    char content[MAX_CONTENT_LEN];
    int likes;
    int timestamp;
} Post;

typedef struct User {
    int id;
    char username[MAX_USERNAME_LEN];
    int *ownPostIds;
    int ownPostCount;
    int ownPostCapacity;
    struct User *next;
} User;

typedef struct HeapNode {
    int postId;
    double score;
} HeapNode;

typedef struct MaxHeap {
    HeapNode data[HEAP_CAPACITY];
    int size;
} MaxHeap;

// ---------- Globals ----------
User *userTable[USER_TABLE_SIZE];
Post posts[MAX_POSTS];
int postCount = 0;
int current_time_sim = 0;

// ---------- Hash Table ----------
unsigned int hash_username(const char *s) {
    unsigned int h = 0;
    while (*s) h = (h * 131) + (unsigned char)*s++;
    return h % USER_TABLE_SIZE;
}

User *user_find(const char *username) {
    unsigned int h = hash_username(username);
    User *cur = userTable[h];
    while (cur) {
        if (strcmp(cur->username, username) == 0) return cur;
        cur = cur->next;
    }
    return NULL;
}

User *user_create(int id, const char *username) {
    User *u = malloc(sizeof(User));
    u->id = id;
    strncpy(u->username, username, MAX_USERNAME_LEN - 1);
    u->username[MAX_USERNAME_LEN - 1] = '\0';
    u->ownPostCapacity = 4;
    u->ownPostCount = 0;
    u->ownPostIds = malloc(sizeof(int) * u->ownPostCapacity);
    u->next = NULL;
    return u;
}

void user_insert(User *u) {
    unsigned int h = hash_username(u->username);
    u->next = userTable[h];
    userTable[h] = u;
}

void user_add_post(User *u, int postId) {
    if (u->ownPostCount >= u->ownPostCapacity) {
        u->ownPostCapacity *= 2;
        u->ownPostIds = realloc(u->ownPostIds, sizeof(int) * u->ownPostCapacity);
    }
    u->ownPostIds[u->ownPostCount++] = postId;
}

// ---------- Post Handling ----------
int now() { return ++current_time_sim; }

int create_post(int authorUserId, const char *content) {
    if (postCount >= MAX_POSTS) return -1;
    Post *p = &posts[postCount];
    p->id = postCount;
    p->authorUserId = authorUserId;
    strncpy(p->content, content, MAX_CONTENT_LEN - 1);
    p->content[MAX_CONTENT_LEN - 1] = '\0';
    p->likes = 0;
    p->timestamp = now();
    return postCount++;
}

void like_post(int postId) {
    if (postId < 0 || postId >= postCount) {
        printf("Invalid Post ID!\n");
        return;
    }
    posts[postId].likes++;
}

// ---------- Heap ----------
void heap_init(MaxHeap *h) { h->size = 0; }

void heap_swap(HeapNode *a, HeapNode *b) {
    HeapNode t = *a; *a = *b; *b = t;
}

void heap_push(MaxHeap *h, int postId, double score) {
    if (h->size >= HEAP_CAPACITY) return;
    int i = h->size++;
    h->data[i].postId = postId;
    h->data[i].score = score;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (h->data[p].score >= h->data[i].score) break;
        heap_swap(&h->data[p], &h->data[i]);
        i = p;
    }
}

HeapNode heap_pop(MaxHeap *h) {
    HeapNode res = {-1, 0};
    if (h->size == 0) return res;
    res = h->data[0];
    h->data[0] = h->data[--h->size];
    int i = 0;
    while (1) {
        int l = 2*i+1, r = 2*i+2, largest = i;
        if (l < h->size && h->data[l].score > h->data[largest].score) largest = l;
        if (r < h->size && h->data[r].score > h->data[largest].score) largest = r;
        if (largest == i) break;
        heap_swap(&h->data[i], &h->data[largest]);
        i = largest;
    }
    return res;
}

// ---------- Feed Ranking ----------
double compute_score_for_user(int userId, Post *p, double w_likes, double w_recency) {
    int age = current_time_sim - p->timestamp;
    if (age < 0) age = 0;
    double score = w_likes * log(1 + p->likes) + w_recency * (1.0 / (age + 1));
    if (p->authorUserId == userId) score *= 1.1;
    return score;
}

void show_ranked_feed(int userId, int topN, double w_likes, double w_recency) {
    MaxHeap heap; heap_init(&heap);
    for (int i = 0; i < postCount; i++) {
        double s = compute_score_for_user(userId, &posts[i], w_likes, w_recency);
        heap_push(&heap, posts[i].id, s);
    }

    printf("\nTop %d Posts for User %d:\n", topN, userId);
    for (int i = 0; i < topN && heap.size > 0; i++) {
        HeapNode hn = heap_pop(&heap);
        Post *p = &posts[hn.postId];
        printf("%d) [Post ID: %d] Author ID: %d | Likes: %d | Score: %.2f\n   \"%s\"\n",
               i+1, p->id, p->authorUserId, p->likes, hn.score, p->content);
    }
}

// ---------- Menu ----------
void show_all_posts() {
    printf("\nAll Posts:\n");
    for (int i = 0; i < postCount; i++) {
        printf("[%d] Author: %d | Likes: %d | \"%s\"\n",
               posts[i].id, posts[i].authorUserId, posts[i].likes, posts[i].content);
    }
}

// ---------- MAIN ----------
int main() {
    int choice;
    int userCount = 0;

    while (1) {
        printf("\n===== Social Media Feed Ranking =====\n");
        printf("1. Create User\n");
        printf("2. Create Post\n");
        printf("3. Like a Post\n");
        printf("4. Show Ranked Feed\n");
        printf("5. Show All Posts\n");
        printf("6. Exit\n");
        printf("Enter choice: ");
        scanf("%d", &choice);
        getchar();

        if (choice == 1) {
            char name[MAX_USERNAME_LEN];
            printf("Enter username: ");
            scanf("%s", name);
            if (user_find(name)) {
                printf("User already exists!\n");
            } else {
                userCount++;
                User *u = user_create(userCount, name);
                user_insert(u);
                printf("User created with ID %d.\n", u->id);
            }
        }
        else if (choice == 2) {
            char name[MAX_USERNAME_LEN], content[MAX_CONTENT_LEN];
            printf("Enter username: ");
            scanf("%s", name);
            User *u = user_find(name);
            if (!u) {
                printf("User not found!\n");
                continue;
            }
            getchar();
            printf("Enter post content: ");
            fgets(content, sizeof(content), stdin);
            content[strcspn(content, "\n")] = '\0';
            int pid = create_post(u->id, content);
            user_add_post(u, pid);
            printf("Post created with ID %d.\n", pid);
        }
        else if (choice == 3) {
            int id;
            printf("Enter post ID to like: ");
            scanf("%d", &id);
            like_post(id);
        }
        else if (choice == 4) {
            char name[MAX_USERNAME_LEN];
            int n;
            printf("Enter username: ");
            scanf("%s", name);
            User *u = user_find(name);
            if (!u) {
                printf("User not found!\n");
                continue;
            }

            // ⭐ User preference for ranking
            int pref;
            double w_likes, w_recency;
            printf("\nHow would you like to rank your feed?\n");
            printf("1. Prioritize Likes\n");
            printf("2. Prioritize Recency\n");
            printf("3. Balanced\n");
            printf("Enter choice (1-3): ");
            scanf("%d", &pref);

            if (pref == 1) {
                w_likes = 10.0; w_recency = 2.0;
                printf("Feed will prioritize Likes.\n");
            } else if (pref == 2) {
                w_likes = 2.0; w_recency = 10.0;
                printf("Feed will prioritize Recency.\n");
            } else {
                w_likes = 5.0; w_recency = 5.0;
                printf("Feed will be Balanced.\n");
            }

            printf("Enter number of top posts to view: ");
            scanf("%d", &n);
            show_ranked_feed(u->id, n, w_likes, w_recency);
        }
        else if (choice == 5) {
            show_all_posts();
        }
        else if (choice == 6) {
            printf("Exiting... Thank you for visiting our Social Media Feed Ranking System!\n");
            break;
        }
        else {
            printf("Invalid choice!\n");
        }
    }

    return 0;
}