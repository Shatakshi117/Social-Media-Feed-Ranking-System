#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <errno.h>
#include <limits.h>

#define MAX_POSTS 1000
#define USER_TABLE_SIZE 101
#define MAX_USERNAME_LEN 32
#define MAX_CONTENT_LEN 128
#define HEAP_CAPACITY MAX_POSTS

/* ---------- Data structures ---------- */
typedef struct Post {
    int id;
    int authorUserId;
    char content[MAX_CONTENT_LEN];
    int likes;
    int timestamp; /* Simulated logical time: increments for each new post. */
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

/* ---------- Global state ---------- */
static User *userTable[USER_TABLE_SIZE];
static Post posts[MAX_POSTS];
static int postCount = 0;
static int current_time_sim = 0;

/* ---------- Safe input helpers ---------- */
static int read_line(const char *prompt, char *buffer, size_t size) {
    if (prompt) {
        fputs(prompt, stdout);
        fflush(stdout);
    }
    if (!fgets(buffer, (int)size, stdin)) return 0;

    size_t len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[len - 1] = '\0';
    } else {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) { }
    }
    return 1;
}

static int read_int(const char *prompt, int *value) {
    char line[128];
    char *end = NULL;
    long parsed;

    if (!read_line(prompt, line, sizeof(line))) return 0;
    errno = 0;
    parsed = strtol(line, &end, 10);
    while (end && (*end == ' ' || *end == '\t' || *end == '\r')) end++;
    if (line[0] == '\0' || end == line || (end && *end != '\0') || errno == ERANGE ||
        parsed < INT_MIN || parsed > INT_MAX) {
        puts("Please enter a valid whole number.");
        return -1;
    }
    *value = (int)parsed;
    return 1;
}

static int read_required_int(const char *prompt, int *value) {
    int status;
    do {
        status = read_int(prompt, value);
        if (status == 0) return 0;
    } while (status < 0);
    return 1;
}

static int read_username(char username[MAX_USERNAME_LEN]) {
    if (!read_line("Enter username (no spaces): ", username, MAX_USERNAME_LEN)) return 0;
    if (username[0] == '\0') {
        puts("Username cannot be empty.");
        return -1;
    }
    if (strchr(username, ' ') || strchr(username, '\t')) {
        puts("Please use a username without spaces.");
        return -1;
    }
    return 1;
}

/* ---------- Hash table with separate chaining ---------- */
static unsigned int hash_username(const char *s) {
    unsigned int h = 0;
    while (*s) h = (h * 131u) + (unsigned char)*s++;
    return h % USER_TABLE_SIZE;
}

static User *user_find(const char *username) {
    unsigned int bucket = hash_username(username);
    User *cur = userTable[bucket];
    while (cur) {
        if (strcmp(cur->username, username) == 0) return cur;
        cur = cur->next;
    }
    return NULL;
}

static User *user_create(int id, const char *username) {
    User *u = (User *)malloc(sizeof(*u));
    if (!u) return NULL;

    u->ownPostCapacity = 4;
    u->ownPostIds = (int *)malloc(sizeof(int) * (size_t)u->ownPostCapacity);
    if (!u->ownPostIds) {
        free(u);
        return NULL;
    }

    u->id = id;
    strncpy(u->username, username, MAX_USERNAME_LEN - 1);
    u->username[MAX_USERNAME_LEN - 1] = '\0';
    u->ownPostCount = 0;
    u->next = NULL;
    return u;
}

static void user_insert(User *u) {
    unsigned int bucket = hash_username(u->username);
    u->next = userTable[bucket];
    userTable[bucket] = u;
}

static int user_reserve_post_slot(User *u) {
    if (u->ownPostCount < u->ownPostCapacity) return 1;
    if (u->ownPostCapacity > INT_MAX / 2) return 0;

    int newCapacity = u->ownPostCapacity * 2;
    int *newIds = (int *)realloc(u->ownPostIds, sizeof(int) * (size_t)newCapacity);
    if (!newIds) return 0;
    u->ownPostIds = newIds;
    u->ownPostCapacity = newCapacity;
    return 1;
}

static void user_add_post_reserved(User *u, int postId) {
    u->ownPostIds[u->ownPostCount++] = postId;
}

/* ---------- Post operations ---------- */
static int create_post(int authorUserId, const char *content) {
    if (postCount >= MAX_POSTS) return -1;

    Post *p = &posts[postCount];
    p->id = postCount;
    p->authorUserId = authorUserId;
    strncpy(p->content, content, MAX_CONTENT_LEN - 1);
    p->content[MAX_CONTENT_LEN - 1] = '\0';
    p->likes = 0;
    p->timestamp = ++current_time_sim;
    return postCount++;
}

static int like_post(int postId) {
    if (postId < 0 || postId >= postCount) {
        puts("Invalid Post ID.");
        return 0;
    }
    if (posts[postId].likes == INT_MAX) {
        puts("Like count has reached its maximum value.");
        return 0;
    }
    posts[postId].likes++;
    printf("Post %d liked. Total likes: %d\n", postId, posts[postId].likes);
    return 1;
}

/* ---------- Max heap ---------- */
static void heap_init(MaxHeap *h) { h->size = 0; }

static void heap_swap(HeapNode *a, HeapNode *b) {
    HeapNode tmp = *a;
    *a = *b;
    *b = tmp;
}

static void heap_push(MaxHeap *h, int postId, double score) {
    if (h->size >= HEAP_CAPACITY) return;
    int i = h->size++;
    h->data[i].postId = postId;
    h->data[i].score = score;
    while (i > 0) {
        int parent = (i - 1) / 2;
        if (h->data[parent].score >= h->data[i].score) break;
        heap_swap(&h->data[parent], &h->data[i]);
        i = parent;
    }
}

static HeapNode heap_pop(MaxHeap *h) {
    HeapNode result = {-1, 0.0};
    if (h->size == 0) return result;
    result = h->data[0];
    h->size--;
    if (h->size == 0) return result;
    h->data[0] = h->data[h->size];

    int i = 0;
    for (;;) {
        int left = 2 * i + 1;
        int right = 2 * i + 2;
        int largest = i;
        if (left < h->size && h->data[left].score > h->data[largest].score) largest = left;
        if (right < h->size && h->data[right].score > h->data[largest].score) largest = right;
        if (largest == i) break;
        heap_swap(&h->data[i], &h->data[largest]);
        i = largest;
    }
    return result;
}

/* ---------- Ranking formula ---------- */
static double compute_score_for_user(int userId, const Post *p,
                                     double w_likes, double w_recency) {
    int age = current_time_sim - p->timestamp;
    if (age < 0) age = 0;
    double score = w_likes * log(1.0 + p->likes) + w_recency * (1.0 / (age + 1.0));
    if (p->authorUserId == userId) score *= 1.1;
    return score;
}

static void show_ranked_feed(int userId, int topN, double w_likes, double w_recency) {
    if (postCount == 0) {
        puts("There are no posts yet. Create a post first.");
        return;
    }
    if (topN <= 0) {
        puts("Number of posts must be greater than zero.");
        return;
    }
    if (topN > postCount) topN = postCount;

    MaxHeap heap;
    heap_init(&heap);
    for (int i = 0; i < postCount; i++) {
        double score = compute_score_for_user(userId, &posts[i], w_likes, w_recency);
        heap_push(&heap, posts[i].id, score);
    }

    printf("\nTop %d posts for User %d:\n", topN, userId);
    for (int i = 0; i < topN && heap.size > 0; i++) {
        HeapNode node = heap_pop(&heap);
        const Post *p = &posts[node.postId];
        printf("%d) [Post ID: %d] Author ID: %d | Likes: %d | Score: %.3f\n   \"%s\"\n",
               i + 1, p->id, p->authorUserId, p->likes, node.score, p->content);
    }
}

static void show_all_posts(void) {
    if (postCount == 0) {
        puts("There are no posts yet.");
        return;
    }
    puts("\nAll posts:");
    for (int i = 0; i < postCount; i++) {
        printf("[%d] Author ID: %d | Likes: %d | \"%s\"\n",
               posts[i].id, posts[i].authorUserId, posts[i].likes, posts[i].content);
    }
}

static void free_all_users(void) {
    for (int i = 0; i < USER_TABLE_SIZE; i++) {
        User *cur = userTable[i];
        while (cur) {
            User *next = cur->next;
            free(cur->ownPostIds);
            free(cur);
            cur = next;
        }
        userTable[i] = NULL;
    }
}

/* ---------- Main menu ---------- */
int main(void) {
    int userCount = 0;
    int running = 1;

    while (running) {
        puts("\n===== Social Media Feed Ranking =====");
        puts("1. Create User");
        puts("2. Create Post");
        puts("3. Like a Post");
        puts("4. Show Ranked Feed");
        puts("5. Show All Posts");
        puts("6. Exit");

        int choice;
        if (!read_required_int("Enter choice: ", &choice)) break;

        switch (choice) {
            case 1: {
                char name[MAX_USERNAME_LEN];
                int status = read_username(name);
                if (status == 0) { running = 0; break; }
                if (status < 0) break;
                if (user_find(name)) {
                    puts("User already exists.");
                    break;
                }
                if (userCount == INT_MAX) {
                    puts("Cannot create more users.");
                    break;
                }
                User *u = user_create(userCount + 1, name);
                if (!u) {
                    puts("Could not allocate memory for the user.");
                    break;
                }
                userCount++;
                user_insert(u);
                printf("User created with ID %d.\n", u->id);
                break;
            }
            case 2: {
                char name[MAX_USERNAME_LEN];
                int status = read_username(name);
                if (status == 0) { running = 0; break; }
                if (status < 0) break;
                User *u = user_find(name);
                if (!u) {
                    puts("User not found. Create the user first.");
                    break;
                }
                char content[MAX_CONTENT_LEN];
                if (!read_line("Enter post content (max 127 characters): ", content, sizeof(content))) {
                    running = 0;
                    break;
                }
                if (content[0] == '\0') {
                    puts("Post content cannot be empty.");
                    break;
                }
                if (postCount >= MAX_POSTS) {
                    printf("Post limit reached (%d posts).\n", MAX_POSTS);
                    break;
                }
                if (!user_reserve_post_slot(u)) {
                    puts("Could not allocate memory to record this user's post.");
                    break;
                }
                int postId = create_post(u->id, content);
                if (postId < 0) {
                    puts("Could not create post: post limit reached.");
                    break;
                }
                user_add_post_reserved(u, postId);
                printf("Post created with ID %d.\n", postId);
                break;
            }
            case 3: {
                int id;
                if (!read_required_int("Enter post ID to like: ", &id)) { running = 0; break; }
                like_post(id);
                break;
            }
            case 4: {
                char name[MAX_USERNAME_LEN];
                int status = read_username(name);
                if (status == 0) { running = 0; break; }
                if (status < 0) break;
                User *u = user_find(name);
                if (!u) {
                    puts("User not found.");
                    break;
                }
                puts("\nRanking preference:");
                puts("1. Prioritize likes");
                puts("2. Prioritize recency");
                puts("3. Balanced");
                int preference;
                if (!read_required_int("Enter choice (1-3): ", &preference)) { running = 0; break; }
                double wLikes, wRecency;
                if (preference == 1) {
                    wLikes = 10.0; wRecency = 2.0;
                    puts("Feed preference: likes.");
                } else if (preference == 2) {
                    wLikes = 2.0; wRecency = 10.0;
                    puts("Feed preference: recency.");
                } else if (preference == 3) {
                    wLikes = 5.0; wRecency = 5.0;
                    puts("Feed preference: balanced.");
                } else {
                    puts("Invalid preference; using balanced ranking.");
                    wLikes = 5.0; wRecency = 5.0;
                }
                int n;
                if (!read_required_int("Enter number of top posts to view: ", &n)) { running = 0; break; }
                show_ranked_feed(u->id, n, wLikes, wRecency);
                break;
            }
            case 5:
                show_all_posts();
                break;
            case 6:
                puts("Exiting. Thank you for using the Social Media Feed Ranking System!");
                running = 0;
                break;
            default:
                puts("Invalid choice. Please enter a number from 1 to 6.");
                break;
        }
    }

    free_all_users();
    return 0;
}
