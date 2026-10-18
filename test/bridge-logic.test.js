'use strict';

const assert = require('assert');
const path = require('path');
const { readRouterData } = require('../bridge/lib/catalog');
const { resolveSeriesIdInput } = require('../bridge/lib/hongguo-web');

const fixture = '{"loaderData":{"cat/page":{"categoryRoute":{"contentType":"real-drama"},"isSuccess":true,"recommendList":[{"series_id":"1234567890123456789","series_name":"测试剧","episode_cnt":12}],"pagination":{"pageNum":1,"totalPages":3}}}}';

(function testReadRouterData() {
  const html = '<script>window._ROUTER_DATA=' + fixture + '</script>';
  const router = readRouterData(html);
  assert.strictEqual(router.loaderData['cat/page'].recommendList[0].series_name, '测试剧');
  console.log('ok readRouterData');
})();

(function testResolveId() {
  assert.strictEqual(resolveSeriesIdInput('1234567890123456789'), '1234567890123456789');
  assert.strictEqual(
    resolveSeriesIdInput('https://hongguoduanju.com/detail?series_id=1234567890123456789'),
    '1234567890123456789'
  );
  console.log('ok resolveSeriesIdInput');
})();

console.log('bridge-logic tests passed');
