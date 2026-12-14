# Aho-Corasick 兒童聊天室髒話過濾器

這個 C++17 命令列原型從文字檔載入字表，掃描每則訊息，以等長星號遮蔽匹配範圍，並回報匹配次數。所有重疊匹配都會計數，重疊位置只需遮蔽一次。比對忽略英文字母大小寫，其他字元切斷匹配並保留於輸出中。

## 編譯與展示

在本資料夾開啟 PowerShell，並使用已安裝的 `g++` 編譯。

```powershell
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic src/main.cpp -o bad-word-filter.exe
.\bad-word-filter.exe data/demo_words.txt "you are so stupid and dumb"
```

```text
you are so ****** and ****
Found 2 bad words
```

省略訊息參數時，程式從標準輸入逐行讀取訊息，並對每行分別輸出遮蔽結果和匹配次數。UTF-8 文字可由標準輸入傳入。Linux 或 macOS 可將輸出檔名設為 `bad-word-filter`，再以 `./bad-word-filter` 執行。

## 字表與比對規則

- `data/demo_words.txt` 是根據企劃的示例與限制手工整理的三詞示範字表。每行一詞，只接受英文字母 `A–Z` 或 `a–z`，可含 UTF-8 BOM、空白行與行首尾空格。大小寫正規化後重複的詞會被拒絕。
- `src/filter.hpp` 的 `match` 回傳零起算的結束位元組索引與字表詞項索引。結束索引計入匹配區間。程式保留不在匹配範圍內的原始位元組。
- 目前採子字串比對，例如 `hello` 會輸出 `****o`。`st*pid` 與 `s t u p i d` 各自保留原樣。原型目前無法辨識非英文字母的詞、刻意變形或語意與上下文。
- 測試中的訊息與效能資料皆為手工例句或程式生成的資料。

## 重跑測試與效能比較

```powershell
python tests/test_cli.py .\bad-word-filter.exe
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic tests/test_filter.cpp -o test-filter.exe
.\test-filter.exe
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic tests/benchmark.cpp -o filter-benchmark.exe
.\filter-benchmark.exe
```

核心測試用固定種子產生 2,000 個案例，並以獨立的逐字比對核對所有命中的結束位置、詞條、遮蔽內容與位元組長度。案例涵蓋重疊、大小寫、標點、NUL 與非 ASCII 位元組。

效能測試為 50、200、1,000 詞各跑一次暖機及九次測量，並交替兩種演算法的執行順序。三組都用同一個 20,000 位元組測試訊息，固定種子為 `20261214`。兩種演算法的字表、比對規則和完整匹配集合一致。報表以毫秒列出建構與搜尋的中位數。建構時間包含字典複製與演算法初始化，搜尋時間包含收集匹配結果。遮蔽、排序與終端機輸出均在計時之外。

`tests/benchmark-results.csv` 記錄一次本機的中位數。環境為 Intel Core i5-12450H、Windows 組建 26300、MSYS2 g++ 16.1.0，採用上述編譯選項。各組均找到 20 筆匹配，且逐筆核對兩種演算法在全部 27 次測量中的匹配位置與詞項。重新執行時，耗時會受當下系統狀態影響。
