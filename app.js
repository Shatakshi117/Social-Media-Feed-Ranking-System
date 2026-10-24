'use strict';
/* The browser talks to server.js. server.js calls the real C ranking engine
   for every feed request; this file does not reimplement the ranking formula. */
const weights = {
  likes: { label: 'Likes 10 · Recency 2', description: 'Engagement has the strongest influence, while newer posts still receive a freshness score.' },
  recent: { label: 'Likes 2 · Recency 10', description: 'Freshness has the strongest influence, while likes still contribute to the score.' },
  balanced: { label: 'Likes 5 · Recency 5', description: 'A balanced mix of engagement and freshness, with a small boost for your own posts.' }
};
const palette = { blue: ['#e5edff', '#4267b2'], pink: ['#ffe7ef', '#c65b83'], green: ['#e0f7ed', '#278d6c'], purple: ['#e9e4ff', '#6550d9'] };
const feedList = document.querySelector('#feed-list');
const template = document.querySelector('#post-template');
const postForm = document.querySelector('#post-form');
const postContent = document.querySelector('#post-content');
const postImage = document.querySelector('#post-image');
const imagePreviewWrap = document.querySelector('#image-preview-wrap');
const imagePreview = document.querySelector('#image-preview');
const removeImageButton = document.querySelector('#remove-image');
let selectedImage = null;
const formMessage = document.querySelector('#form-message');
const sortSelect = document.querySelector('#sort-select');
const authorSelect = document.querySelector('#author-select');
let users = [];
let posts = [];
let logicalTime = 0;
let strategy = 'balanced';
let sortMode = 'rank';
let loading = false;

async function api(url, options = {}) {
  const response = await fetch(url, { ...options, headers: { 'Content-Type': 'application/json', ...(options.headers || {}) } });
  const payload = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(payload.error || `Request failed (${response.status})`);
  return payload;
}
function getUser(id) { return users.find(user => user.id === id) || { name: 'Unknown user', initials: '?', color: 'blue' }; }
function relativeTime(timestamp) {
  const age = Math.max(0, logicalTime - timestamp);
  if (age === 0) return 'just now';
  if (age === 1) return '1 update ago';
  return `${age} updates ago`;
}
function renderFeed() {
  feedList.replaceChildren();
  posts.forEach((post, index) => {
    const card = template.content.firstElementChild.cloneNode(true);
    const user = getUser(post.authorId);
    const avatar = card.querySelector('.author-avatar');
    avatar.textContent = user.initials;
    avatar.style.background = (palette[user.color] || palette.blue)[0];
    avatar.style.color = (palette[user.color] || palette.blue)[1];
    card.querySelector('.author-name').textContent = user.name;
    card.querySelector('.post-time').textContent = relativeTime(post.timestamp);
    card.querySelector('.post-content').textContent = post.content;
    const postImageEl = card.querySelector('.post-image');
    if (post.imageUrl) { postImageEl.src = post.imageUrl; postImageEl.hidden = false; } else { postImageEl.remove(); }
    card.querySelector('.rank-badge').textContent = sortMode === 'rank' ? `#${index + 1} IN FEED` : `POST #${post.id}`;
    card.querySelector('.post-id').textContent = `ID ${post.id}`;
    card.querySelector('.post-score').textContent = Number(post.score || 0).toFixed(2);
    const likeButton = card.querySelector('.like-button');
    likeButton.querySelector('.like-count').textContent = post.likes;
    likeButton.setAttribute('aria-label', `Like post ${post.id}; ${post.likes} likes`);
    likeButton.disabled = loading;
    likeButton.addEventListener('click', async () => {
      likeButton.disabled = true;
      try { await api(`/api/posts/${post.id}/like`, { method: 'POST', body: '{}' }); await refreshFeed(); }
      catch (error) { showMessage(error.message, false); likeButton.disabled = false; }
    });
    const tagContainer = card.querySelector('.post-tags');
    (post.tags || []).forEach(tag => {
      const tagEl = document.createElement('span');
      tagEl.className = 'post-tag'; tagEl.textContent = tag; tagContainer.append(tagEl);
    });
    feedList.append(card);
  });
  document.querySelector('#visible-count').textContent = `${posts.length} ${posts.length === 1 ? 'post' : 'posts'}`;
  document.querySelector('#post-count').textContent = posts.length;
  document.querySelector('#stat-posts').textContent = posts.length;
  document.querySelector('#stat-likes').textContent = posts.reduce((sum, post) => sum + post.likes, 0).toLocaleString();
  document.querySelector('#stat-authors').textContent = new Set(posts.map(post => post.authorId)).size;
}
function renderStrategy() {
  document.querySelectorAll('[data-strategy]').forEach(button => {
    const selected = button.dataset.strategy === strategy;
    button.classList.toggle('selected', selected);
    button.setAttribute('aria-pressed', String(selected));
  });
  document.querySelector('#weights-chip').textContent = weights[strategy].label;
  document.querySelector('#formula-description').textContent = weights[strategy].description;
}
function render() { renderStrategy(); renderFeed(); }
function showMessage(message, success = true) {
  formMessage.style.color = success ? '#279b77' : '#cf5775';
  formMessage.textContent = message;
}
async function refreshFeed() {
  const viewer = Number(authorSelect.value || 4);
  const data = await api(`/api/feed?viewer=${encodeURIComponent(viewer)}&strategy=${encodeURIComponent(strategy)}&sort=${encodeURIComponent(sortMode)}`);
  users = data.users; posts = data.posts; logicalTime = data.logicalTime;
  render();
}
async function initialize() {
  try {
    const state = await api('/api/state');
    users = state.users; logicalTime = state.logicalTime;
    authorSelect.replaceChildren();
    users.forEach(user => {
      const option = document.createElement('option'); option.value = user.id; option.textContent = user.name;
      authorSelect.append(option);
    });
    authorSelect.value = '4';
    await refreshFeed();
    const indicator = document.querySelector('#form-message');
    indicator.textContent = '';
  } catch (error) {
    feedList.innerHTML = '<p class="form-message">Could not connect to the C ranking backend. Start the app with <code>node server.js</code> and open the local URL shown in your terminal.</p>';
    showMessage(error.message, false);
  }
}

document.querySelectorAll('[data-strategy]').forEach(button => {
  button.addEventListener('click', async () => {
    strategy = button.dataset.strategy; sortMode = 'rank'; sortSelect.value = 'rank';
    try { await refreshFeed(); } catch (error) { showMessage(error.message, false); }
  });
});
sortSelect.addEventListener('change', async event => {
  sortMode = event.target.value;
  try { await refreshFeed(); } catch (error) { showMessage(error.message, false); }
});
authorSelect.addEventListener('change', async () => {
  try { await refreshFeed(); } catch (error) { showMessage(error.message, false); }
});
postContent.addEventListener('input', () => { document.querySelector('#char-count').textContent = `${postContent.value.length} / 127`; });
postImage.addEventListener('change', () => {
  const file = postImage.files && postImage.files[0];
  if (!file) { clearSelectedImage(); return; }
  const allowedTypes = ['image/jpeg', 'image/png', 'image/webp', 'image/gif'];
  if (!allowedTypes.includes(file.type)) { clearSelectedImage(); showMessage('Choose a JPG, PNG, WebP, or GIF image.', false); return; }
  if (file.size > 2 * 1024 * 1024) { clearSelectedImage(); showMessage('Images must be 2 MB or smaller.', false); return; }
  selectedImage = file;
  imagePreview.src = URL.createObjectURL(file);
  imagePreviewWrap.hidden = false;
  showMessage('Photo attached. It will be uploaded with your post.');
});
function clearSelectedImage() {
  if (imagePreview.src.startsWith('blob:')) URL.revokeObjectURL(imagePreview.src);
  selectedImage = null;
  postImage.value = '';
  imagePreview.removeAttribute('src');
  imagePreviewWrap.hidden = true;
}
removeImageButton.addEventListener('click', clearSelectedImage);
function fileToDataUrl(file) {
  return new Promise((resolve, reject) => {
    const reader = new FileReader();
    reader.onload = () => resolve(reader.result);
    reader.onerror = () => reject(new Error('Could not read the selected image.'));
    reader.readAsDataURL(file);
  });
}
document.querySelector('#jump-compose').addEventListener('click', () => {
  document.querySelector('#compose').scrollIntoView({ behavior: 'smooth', block: 'center' });
  postContent.focus({ preventScroll: true });
});
postForm.addEventListener('submit', async event => {
  event.preventDefault();
  const content = postContent.value.trim();
  if (!content) { showMessage('Please write something before publishing.', false); postContent.focus(); return; }
  try {
    const imageData = selectedImage ? await fileToDataUrl(selectedImage) : null;
    await api('/api/posts', { method: 'POST', body: JSON.stringify({ authorId: Number(authorSelect.value), content, imageData }) });
    postContent.value = '';
    clearSelectedImage();
    document.querySelector('#char-count').textContent = '0 / 127';
    showMessage('Post published to the server and ranked by the C engine.');
    sortMode = 'rank'; sortSelect.value = 'rank';
    await refreshFeed();
  } catch (error) { showMessage(error.message, false); }
});
initialize();
