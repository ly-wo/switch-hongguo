'use strict';

// Adapted from upstream hongguo-drama src/native/hongguo.js web-only paths (GPL-3.0)

const { URL } = require('url');
const { fetchText, WEB_UA } = require('./http');
const { readRouterData } = require('./catalog');
const { isPublicMediaUrl } = require('./media-guard');

const SITE_ORIGIN = 'https://hongguoduanju.com';
const WEB_REFERER = SITE_ORIGIN + '/';

function normalizeVideoUrl(raw) {
  return String(raw || '')
    .replace(/\\u002F/g, '/')
    .replace(/\\u0026/g, '&')
    .replace(/&amp;/g, '&')
    .replace(/([?&])Range=[^&]*/gi, '$1')
    .replace(/[?&]$/, '');
}

function pickJsonString(text, key) {
  const m = text.match(new RegExp('"' + key + '"\\s*:\\s*"([^"]*)"'));
  return m ? m[1].replace(/\\u002F/g, '/').replace(/\\u0026/g, '&') : '';
}

function contentUrlMatchesVid(href, vid) {
  try {
    const path = new URL(href).pathname;
    return path.indexOf('/video/public/' + String(vid) + '/') >= 0
      || /\/video\/public\/\d+\/\d+p\.mp4$/.test(path) && path.indexOf(String(vid)) >= 0;
  } catch (_) {
    return false;
  }
}

/**
 * VideoObject.url / @id may be canonical /player/{seriesId} (no vid segment) on episode 1.
 * Router publicVideoSeo + contentUrl path must still match the requested vid.
 */
function matchesPlayerRef(value, actualSid, vid) {
  try {
    const target = new URL(String(value).split('#')[0], SITE_ORIGIN);
    if (target.origin !== SITE_ORIGIN || target.username || target.password) return false;
    const p = target.pathname.replace(/\/$/, '');
    if (p === '/player/' + actualSid + '/' + String(vid)) return true;
    if (p === '/player/' + actualSid) return true;
    return false;
  } catch (_) {
    return false;
  }
}

function validatePlayerRouter(data, vid, sid) {
  if (!data || data.isSuccess === false) return false;
  const actualSid = String(data.series_id || '');
  if (!/^\d+$/.test(actualSid) || String(data.vid) !== String(vid)) return false;
  if (sid && actualSid !== String(sid)) return false;
  if (String(data.seriesDetail && data.seriesDetail.series_id) !== actualSid) return false;
  const seo = data.publicVideoSeo;
  if (!seo || seo.available !== true) return false;
  if (String(seo.itemId) !== String(vid)) return false;
  if (String(seo.seriesId) !== actualSid) return false;
  return true;
}

function parsePlayFromPlayerHtml(html, vid, sid) {
  const router = readRouterData(html);
  const data = router.loaderData && router.loaderData['player_(series_id)/(vid)/page'];
  const actualSid = String(data && data.series_id || '');
  if (!validatePlayerRouter(data, vid, sid)) return null;

  const scripts = String(html).match(/<script\b([^>]*)>([\s\S]*?)<\/script\s*>/gi) || [];
  for (let s = 0; s < scripts.length; s++) {
    const block = scripts[s];
    if (!/type\s*=\s*["']application\/ld\+json["']/i.test(block)) continue;
    const body = block.replace(/^<script[^>]*>/i, '').replace(/<\/script\s*>$/i, '');
    let video;
    try { video = JSON.parse(body); } catch (_) { continue; }
    if (!video || video['@type'] !== 'VideoObject') continue;
    if (!matchesPlayerRef(video.url, actualSid, vid)) continue;
    if (video['@id'] && !matchesPlayerRef(video['@id'], actualSid, vid)) continue;
    let videoUrl;
    try { videoUrl = new URL(normalizeVideoUrl(video.contentUrl)); } catch (_) { continue; }
    if (!contentUrlMatchesVid(videoUrl.href, vid)) continue;
    if (!isPublicMediaUrl(videoUrl.href)) continue;
    return {
      url: videoUrl.href,
      source: 'web',
      vid: String(vid),
      referer: WEB_REFERER,
      userAgent: WEB_UA,
    };
  }
  return null;
}

async function fetchEpisodeListFromWeb(seriesId) {
  const html = await fetchText(SITE_ORIGIN + '/player/' + encodeURIComponent(seriesId));
  const m = html.match(/"vid_list"\s*:\s*\[([^\]]*)\]/);
  if (!m) throw new Error('官网页面未找到分集数据');
  const vids = m[1].split(',').map((s) => s.trim().replace(/^"|"$/g, '')).filter((s) => /^\d+$/.test(s));
  if (!vids.length) throw new Error('分集列表为空');
  const seriesTitle = pickJsonString(html, 'series_name') || '未命名短剧';
  const cover = pickJsonString(html, 'series_cover');
  const accessible = html.match(/"accessible_episode_cnt"\s*:\s*(\d+)/);
  const webAccessibleEpisodes = accessible ? Math.min(Number(accessible[1]), vids.length) : null;
  const episodes = vids.map((vid, i) => ({
    vid,
    vid_index: i + 1,
    series_id: String(seriesId),
    web_available: webAccessibleEpisodes === null ? true : i < webAccessibleEpisodes,
  }));
  return {
    series_id: String(seriesId),
    series_title: seriesTitle,
    cover,
    total: episodes.length,
    episodes,
    source: 'web',
  };
}

async function fetchPlayUrlFromWeb(vid, sid) {
  const candidates = [];
  if (sid) candidates.push(SITE_ORIGIN + '/player/' + encodeURIComponent(sid) + '/' + encodeURIComponent(vid));
  candidates.push(SITE_ORIGIN + '/player/_/' + encodeURIComponent(vid));
  for (let i = 0; i < candidates.length; i++) {
    try {
      const html = await fetchText(candidates[i], { timeout: 12000 });
      const hit = parsePlayFromPlayerHtml(html, vid, sid);
      if (hit) return hit;
    } catch (_) { /* try next candidate */ }
  }
  return null;
}

function resolveSeriesIdInput(input) {
  const trimmed = String(input || '').trim();
  if (/^\d{6,30}$/.test(trimmed)) return trimmed;
  const link = trimmed.match(/https?:\/\/[^\s]+/i);
  if (link) {
    try {
      const url = new URL(link[0]);
      const fromQuery = url.searchParams.get('video_series_id') || url.searchParams.get('series_id');
      if (/^\d{6,30}$/.test(fromQuery || '')) return fromQuery;
      const player = url.pathname.match(/^\/player\/(\d{6,30})/);
      if (player) return player[1];
    } catch (_) { /* ignore */ }
  }
  throw new Error('请输入有效的剧集 ID 或红果分享链接');
}

module.exports = {
  fetchEpisodeListFromWeb,
  fetchPlayUrlFromWeb,
  parsePlayFromPlayerHtml,
  matchesPlayerRef,
  validatePlayerRouter,
  contentUrlMatchesVid,
  resolveSeriesIdInput,
  SITE_ORIGIN,
};
