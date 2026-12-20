Mở Terminal tại thư mục gốc chứa CMakeLists.txt và dán đúng 1 lệnh:

```powershell
Get-ChildItem -Recurse -File -Include *.h,*.hpp,*.cpp,*.c |
  Where-Object { $_.FullName -notmatch '\\(build|out|\.git|\.vs|CMakeFiles)\\' } |
  ForEach-Object {
    $rel = $_.FullName.Substring((Get-Location).Path.Length + 1)
    "===== FILE: $rel ====="
    Get-Content $_.FullName -Raw -Encoding UTF8
    ""
  } | Set-Content -Path "project_bundle.txt" -Encoding UTF8

```
powershell sẽ báo lỗi nhiều dòng nhưng không sao, chọn paste anyway là được.


Linux / macOS (Bash):
```bash
find . -type f \( -name '*.h' -o -name '*.hpp' -o -name '*.cpp' -o -name '*.c' \) \
  -not -path './build/*' -not -path './out/*' -not -path './.git/*' | sort | while read -r f; do
  printf "===== FILE: %s =====\n" "$f"
  cat "$f"
  printf "\n\n"
done > project_bundle.txt

```