# Vibely — Social Media Feed Ranking System

Vibely is a C-based social-feed ranking project with a responsive HTML/CSS/JavaScript frontend. The browser sends requests to a small Node.js API server, and **the actual ranking scores and ranked order are computed by a compiled C program using a max-heap**.

## Features

- C implementation of weighted engagement/recency ranking with a max-heap
- Hash-table user lookup and safe input handling in the standalone C CLI
- HTML/CSS/JavaScript responsive feed UI
- Create text posts or attach images (JPG, PNG, WebP, GIF; up to 2 MB)
- Like posts through API endpoints
- Likes-first, recency-first, and balanced ranking strategies
- Rank scores returned by the C ranking engine
- Sort by ranking score, newest, or likes

## Requirements

- Node.js 18 or newer
- GCC available on your PATH (the server compiles `src/ranking_engine.c` on startup)

## Run the connected app

From the project root:

```bash
node server.js
```

The server compiles the C ranking engine and prints a local URL, normally `http://127.0.0.1:3000`. Open that URL in your browser. **Do not open `frontend/index.html` directly**; the API calls require the server.

On Windows, install a GCC distribution such as MinGW-w64 and ensure `gcc` is available in Command Prompt or PowerShell. Then run `node server.js` from the extracted project directory.

## Architecture

```text
Browser (HTML + CSS + JavaScript)
          | fetch() / JSON
          v
Node.js HTTP API (server.js)
          | passes post IDs, authors, likes, timestamps and weights to stdin
          v
C ranking worker (src/ranking_engine.c)
          | max-heap ranked IDs + scores
          v
Node.js API returns ranked posts to the browser
```

The API holds the demo's posts in server memory; data resets when the server restarts. The C worker calculates each score using:

```text
age = max(0, simulated_current_time - post_timestamp)
score = likes_weight * ln(1 + likes) + recency_weight / (age + 1)
if post.authorUserId == viewer.id:
    score *= 1.1
```

Weights:

| Strategy | Likes weight | Recency weight |
|---|---:|---:|
| Likes-first | 10 | 2 |
| Recency-first | 2 | 10 |
| Balanced | 5 | 5 |

Timestamps are simulated logical ticks, not wall-clock time. This is an educational prototype and is not a production social network.

## Standalone C CLI (optional)

The original command-line interface is retained in `src/SOCIALMEDIA.c`:

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic src/SOCIALMEDIA.c -o social-feed -lm
./social-feed
```

On Windows with MinGW, use `social-feed.exe` instead of `./social-feed`.

## API routes

- `GET /api/state` — users and initial state
- `GET /api/feed?viewer=4&strategy=balanced&sort=rank` — posts ranked using the C worker
- `POST /api/posts` — JSON body `{ "authorId": 4, "content": "Hello feed", "imageData": "data:image/png;base64,..." }`; `imageData` is optional
- Uploaded images are saved in the local `uploads/` directory and served from `/uploads/...`
- `POST /api/posts/:id/like` — increment a post's like count

## Resume note

After you run and test the integrated app yourself, an accurate description is: “Built a C-based social media feed ranking prototype using a max-heap and weighted engagement/recency scoring, integrated with a responsive HTML/CSS/JavaScript frontend through a Node.js API.” Only use this if you can explain the C ranking worker and API flow.


## Image posts

Use the **Add a photo** control in the compose panel to attach a JPG, PNG, WebP, or GIF image up to 2 MB. The UI shows a preview before publishing. The Node.js server validates the type and size, saves the image in `uploads/`, and includes its URL with the post returned to the frontend. Uploaded images are local runtime files and are not automatically committed to GitHub; the demo posts and post data still reset when the server restarts.
