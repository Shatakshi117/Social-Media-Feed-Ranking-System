/* Small C ranking worker used by the HTTP API. Reads whitespace-delimited
   ranking inputs from stdin and emits: post_id score\n for each ranked post. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define MAX_POSTS 1000

typedef struct { int id, author_id, likes, timestamp; } Post;
typedef struct { int post_id; double score; } HeapNode;
typedef struct { HeapNode data[MAX_POSTS]; int size; } MaxHeap;

static void swap(HeapNode *a, HeapNode *b) { HeapNode t = *a; *a = *b; *b = t; }
static void push(MaxHeap *h, int id, double score) {
    if (h->size >= MAX_POSTS) return;
    int i = h->size++;
    h->data[i] = (HeapNode){id, score};
    while (i > 0) {
        int p = (i - 1) / 2;
        if (h->data[p].score >= h->data[i].score) break;
        swap(&h->data[p], &h->data[i]); i = p;
    }
}
static HeapNode pop(MaxHeap *h) {
    HeapNode out = {-1, 0.0};
    if (!h->size) return out;
    out = h->data[0];
    h->size--;
    if (!h->size) return out;
    h->data[0] = h->data[h->size];
    int i = 0;
    for (;;) {
        int l = 2*i+1, r = 2*i+2, m = i;
        if (l < h->size && h->data[l].score > h->data[m].score) m = l;
        if (r < h->size && h->data[r].score > h->data[m].score) m = r;
        if (m == i) break;
        swap(&h->data[i], &h->data[m]); i = m;
    }
    return out;
}
int main(void) {
    int viewer, now, n;
    double likes_weight, recency_weight;
    if (scanf("%d %lf %lf %d %d", &viewer, &likes_weight, &recency_weight, &now, &n) != 5 || n < 0 || n > MAX_POSTS) return 2;
    Post posts[MAX_POSTS];
    MaxHeap heap = { .size = 0 };
    for (int i = 0; i < n; i++) {
        if (scanf("%d %d %d %d", &posts[i].id, &posts[i].author_id, &posts[i].likes, &posts[i].timestamp) != 4) return 3;
        int age = now - posts[i].timestamp;
        if (age < 0) age = 0;
        double score = likes_weight * log(1.0 + posts[i].likes) + recency_weight / (age + 1.0);
        if (posts[i].author_id == viewer) score *= 1.1;
        push(&heap, posts[i].id, score);
    }
    while (heap.size) {
        HeapNode node = pop(&heap);
        printf("%d %.10f\n", node.post_id, node.score);
    }
    return 0;
}
