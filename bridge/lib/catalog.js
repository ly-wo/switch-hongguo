'use strict';

// Adapted from upstream hongguo-drama src/native/catalog.js (GPL-3.0)

const { fetchText } = require('./http');

const SITE = 'https://hongguoduanju.com';
const CATEGORIES = new Set(['real-drama', 'comic-drama', 'ai-drama', 'comic']);
const RANKINGS = new Set(['hot-drama', 'hot-real-drama', 'hot-comic-drama', 'hot-ai-drama']);
const TIMEOUT_MS = 15000;

function readRouterData(html) {
  const match = String(html).match(/(?:window\.)?_ROUTER_DATA\s*=\s*(\{)/);
  if (!match) throw new Error('来源页面未返回目录数据');
  const start = match.index + match[0].length - 1;
  let depth = 0;
  let quoted = false;
  let escaped = false;
  for (let i = start; i < html.length; i++) {
    const char = html[i];
    if (quoted) {
      if (escaped) escaped = false;
      else if (char === '\\') escaped = true;
      else if (char === '"') quoted = false;
    } else if (char === '"') quoted = true;
    else if (char === '{') depth++;
    else if (char === '}' && --depth === 0) return JSON.parse(html.slice(start, i + 1));
  }
  throw new Error('来源目录数据不完整');
}

function parseCatalog(html, category, page, sourceUrl) {
  const router = readRouterData(html);
  const data = Object.values(router.loaderData || {}).find((value) => value && value.categoryRoute && value.categoryRoute.contentType === category);
  if (!data || data.isSuccess === false || !Array.isArray(data.recommendList)) {
    throw new Error('来源目录暂不可用');
  }
  if (category === 'comic') {
    return {
      success: true, results: [], page: 1, total: 0, totalPages: 0, genres: [],
      unsupported: true, emptyMessage: '漫画为图文内容，本移植不支持视频播放。',
      sourceUrl,
    };
  }
  const seen = new Set();
  const results = data.recommendList.filter((item) => {
    if (!/^\d{6,}$/.test(String(item && item.series_id)) || typeof item.series_name !== 'string' || !item.series_name.trim() || seen.has(String(item.series_id))) return false;
    seen.add(String(item.series_id));
    return true;
  }).map((item) => ({
    series_id: String(item.series_id),
    series_title: item.series_name.trim(),
    cover: item.series_cover || '',
    episode_count: Number(item.episode_cnt) || 0,
    url: SITE + '/detail?series_id=' + item.series_id,
  }));
  return {
    success: true,
    results,
    page: Number(data.pagination && data.pagination.pageNum) || page,
    total: Number(data.pagination && data.pagination.total) || 0,
    totalPages: Number(data.pagination && data.pagination.totalPages) || 0,
    sourceUrl,
  };
}

async function browseList(options) {
  const category = (options && options.category) || 'real-drama';
  const page = Math.max(1, parseInt((options && options.page) || '1', 10) || 1);
  const ranking = RANKINGS.has(category);
  if (!CATEGORIES.has(category) && !ranking) return { success: false, error: '无效分类' };
  const url = SITE + '/' + (ranking ? 'rank' : 'category') + '/' + category + (page > 1 ? '?page=' + page : '');
  try {
    const html = await fetchText(url, { timeout: TIMEOUT_MS });
    if (ranking) {
      return { success: false, error: '榜单浏览暂未接入 Switch 桥接页，请使用真人剧目录或剧集 ID', sourceUrl: url };
    }
    return parseCatalog(html, category, page, url);
  } catch (err) {
    return { success: false, error: err.message, sourceUrl: url };
  }
}

module.exports = { browseList, readRouterData, SITE };
