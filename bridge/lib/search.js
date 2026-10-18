'use strict';

const { fetchText } = require('./http');
const { readRouterData, SITE } = require('./catalog');

function collectSeries(node, out, seen) {
  if (!node || typeof node !== 'object') return;
  if (Array.isArray(node)) {
    for (let i = 0; i < node.length; i++) collectSeries(node[i], out, seen);
    return;
  }
  const sid = node.series_id != null ? String(node.series_id) : '';
  const title = typeof node.series_name === 'string' ? node.series_name.trim()
    : typeof node.series_title === 'string' ? node.series_title.trim() : '';
  if (/^\d{6,}$/.test(sid) && title && !seen.has(sid)) {
    seen.add(sid);
    out.push({
      series_id: sid,
      series_title: title,
      cover: typeof node.series_cover === 'string' ? node.series_cover : '',
      episode_count: Number(node.episode_cnt) || 0,
      url: SITE + '/detail?series_id=' + sid,
    });
  }
  const keys = Object.keys(node);
  for (let k = 0; k < keys.length; k++) collectSeries(node[keys[k]], out, seen);
}

async function searchSeries(keyword) {
  const kw = String(keyword || '').trim();
  if (!kw) return { success: false, error: '请输入搜索关键词' };
  const url = SITE + '/search/' + encodeURIComponent(kw);
  try {
    const html = await fetchText(url, { timeout: 15000 });
    const router = readRouterData(html);
    const results = [];
    const seen = new Set();
    collectSeries(router, results, seen);
    return {
      success: true,
      results,
      page: 1,
      total: results.length,
      sourceUrl: url,
      note: results.length ? '' : '未在公开搜索页解析到结果，可改用剧集 ID 打开',
    };
  } catch (err) {
    return { success: false, error: err.message, sourceUrl: url };
  }
}

module.exports = { searchSeries };
