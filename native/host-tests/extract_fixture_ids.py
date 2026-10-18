import re, json, sys
path = sys.argv[1]
h = open(path, "r", encoding="utf-8", errors="ignore").read()
for pat in [r'"series_id"\s*:\s*"?(\d+)"?', r'"vid"\s*:\s*"?(\d+)"?']:
    m = re.search(pat, h)
    print(pat, m.group(1) if m else None)
# count review objects with content
print("content_keys", len(re.findall(r'"content"\s*:', h)))
