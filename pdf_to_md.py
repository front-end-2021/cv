"""
Chuyển PDF sang Markdown.

- Trang có lớp text: dùng pymupdf4llm để giữ tiêu đề, danh sách, bảng, khối code.
- Trang scan (ít text hoặc là một ảnh phủ gần kín trang): OCR toàn trang qua Ollama (PaddleOCR-VL).
- Hình lớn nằm trong trang text: OCR riêng vùng hình (có thể tắt).
- Mỗi trang được lưu vào một file riêng trong thư mục cache, rồi ghép lại theo đúng thứ tự.
  Trang lỗi không được lưu, nên lần chạy sau sẽ tự thử lại.
- Cuối cùng in báo cáo các trang lỗi hoặc đáng ngờ để bạn so lại với PDF.

Cài đặt:  pip install pymupdf pymupdf4llm ollama
"""

import os
import re
import time
from collections import Counter

import pymupdf
import ollama

try:
    import pymupdf4llm
except ImportError:
    pymupdf4llm = None
    print("[Cảnh báo] Chưa cài pymupdf4llm -> trang text sẽ chỉ là chữ trơn. "
          "Cài bằng: pip install pymupdf4llm")


# ----------------------------------------------------------------------------
# Cache từng trang
# ----------------------------------------------------------------------------

def page_cache_path(cache_dir, page_no):
    return os.path.join(cache_dir, f"page_{page_no:04d}.md")


def load_done_pages(cache_dir):
    """Trang nào đã có file cache thì coi là đã xong."""
    if not os.path.isdir(cache_dir):
        return set()
    done = set()
    for name in os.listdir(cache_dir):
        m = re.fullmatch(r"page_(\d+)\.md", name)
        if m:
            done.add(int(m.group(1)))
    return done


def save_page(cache_dir, page_no, content):
    """Ghi ra file tạm rồi đổi tên, để không bao giờ có file trang bị ghi dở."""
    path = page_cache_path(cache_dir, page_no)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        f.write(content)
    os.replace(tmp, path)


# ----------------------------------------------------------------------------
# Phân loại trang
# ----------------------------------------------------------------------------

def analyze_page(page, min_image_ratio):
    """Trả về: số ký tự text (bỏ khoảng trắng), tỷ lệ diện tích ảnh lớn nhất, danh sách vùng ảnh lớn."""
    text = page.get_text("text", sort=True)
    clean_len = len(re.sub(r"\s+", "", text))

    page_area = abs(page.rect)
    max_ratio = 0.0
    big_images = []
    for info in page.get_image_info():
        r = pymupdf.Rect(info["bbox"]) & page.rect
        if r.is_empty:
            continue
        ratio = abs(r) / page_area
        max_ratio = max(max_ratio, ratio)
        if ratio >= min_image_ratio:
            big_images.append(r)
    return clean_len, max_ratio, big_images


# ----------------------------------------------------------------------------
# Ollama
# ----------------------------------------------------------------------------

def check_model(client, model_name):
    try:
        client.show(model_name)
    except Exception as e:
        raise SystemExit(
            f"[LỖI] Không dùng được model '{model_name}' trên Ollama: {e}\n"
            f"Kiểm tra Ollama đang chạy và tên model bằng lệnh: ollama list"
        )


def call_ollama_with_retry(client, model_name, img_bytes, prompt, label,
                           max_retries=3, retry_delay=5,
                           num_ctx=16384, num_predict=4096):
    for attempt in range(1, max_retries + 1):
        try:
            response = client.chat(
                model=model_name,
                messages=[{"role": "user", "content": prompt, "images": [img_bytes]}],
                options={
                    "temperature": 0.0,
                    "num_ctx": num_ctx,
                    "num_predict": num_predict,   # chặn lặp vô hạn
                    "repeat_penalty": 1.1,
                },
            )
            content = (response["message"]["content"] or "").strip()
            if not content:
                raise ValueError("Model trả về rỗng")
            return content
        except Exception as e:
            print(f"   [Cảnh báo] {label} lỗi ở lần thử {attempt}/{max_retries}: {e}")
            if attempt < max_retries:
                wait = retry_delay * attempt
                print(f"   -> Đợi {wait} giây rồi thử lại...")
                time.sleep(wait)
            else:
                raise RuntimeError(f"{label} thất bại sau {max_retries} lần thử.") from e


def render_png(page, dpi, clip=None, max_side=2000):
    """Render PNG, tự giảm DPI nếu ảnh vượt max_side px (tránh tốn token/timeout)."""
    rect = clip or page.rect
    longest_pt = max(rect.width, rect.height)
    dpi = min(dpi, int(max_side * 72 / longest_pt))
    return page.get_pixmap(dpi=max(dpi, 72), clip=clip).tobytes("png")


# ----------------------------------------------------------------------------
# Xử lý từng loại trang
# ----------------------------------------------------------------------------

def text_page_to_md(doc, page_index):
    if pymupdf4llm is not None:
        try:
            try:
                # Bản mới tự OCR bằng Tesseract; tắt đi vì trang text không cần OCR
                md = pymupdf4llm.to_markdown(doc, pages=[page_index], show_progress=False,
                                             use_ocr=False)
            except TypeError:  # bản cũ không có tham số use_ocr
                md = pymupdf4llm.to_markdown(doc, pages=[page_index], show_progress=False)
            return md.strip()
        except Exception as e:
            print(f"   [Cảnh báo] pymupdf4llm lỗi, dùng chữ trơn thay thế: {e}")
    return doc[page_index].get_text("text", sort=True).strip()


def looks_repetitive(md, min_lines=15, max_share=0.3):
    """Phát hiện model bị lặp một dòng nhiều lần."""
    lines = [l.strip() for l in md.splitlines() if l.strip()]
    if len(lines) < min_lines:
        return False
    _, count = Counter(lines).most_common(1)[0]
    return count / len(lines) > max_share


def strip_md(md):
    """Bỏ ký hiệu Markdown để đếm ký tự so với PDF."""
    md = re.sub(r"<!--.*?-->", "", md, flags=re.S)
    md = re.sub(r"[#*_`|>\-\[\]()!]", "", md)
    return re.sub(r"\s+", "", md)


# ----------------------------------------------------------------------------
# Hàm chính
# ----------------------------------------------------------------------------

def pdf_to_markdown(
    pdf_path,
    output_md_path,
    model_name="hf.co/PaddlePaddle/PaddleOCR-VL-1.8-GGUF",
    dpi=150,
    min_chars=50,              # ít hơn số ký tự này -> coi là trang scan
    full_image_ratio=0.85,     # ảnh phủ >= 85% trang -> coi là trang scan (kể cả có lớp OCR sẵn)
    ocr_images=True,           # OCR thêm các hình lớn nằm trong trang text
    min_image_ratio=0.15,      # hình chiếm >= 15% trang mới OCR
    timeout_seconds=300.0,
    max_retries=3,
    cache_dir=None,
):
    cache_dir = cache_dir or os.path.splitext(output_md_path)[0] + "_pages"
    os.makedirs(cache_dir, exist_ok=True)

    done_pages = load_done_pages(cache_dir)
    client = ollama.Client(timeout=timeout_seconds)
    model_checked = False

    failed, suspicious = [], []

    with pymupdf.open(pdf_path) as doc:
        total = len(doc)
        print(f"Đang xử lý {total} trang từ: {pdf_path}")
        if done_pages:
            print(f"Đã có {len(done_pages)} trang xong từ lần chạy trước, sẽ bỏ qua.")

        for page_index, page in enumerate(doc):
            page_no = page_index + 1
            if page_no in done_pages:
                continue

            clean_len, max_img_ratio, big_images = analyze_page(page, min_image_ratio)
            is_scan = clean_len < min_chars or max_img_ratio >= full_image_ratio
            needs_ocr = is_scan or (ocr_images and big_images)

            if needs_ocr and not model_checked:
                check_model(client, model_name)
                model_checked = True

            try:
                if is_scan:
                    print(f"-> Trang {page_no}/{total}: [SCAN] OCR toàn trang...")
                    page_md = call_ollama_with_retry(
                        client, model_name, render_png(page, dpi), "OCR:",
                        f"Trang {page_no}", max_retries=max_retries)
                    kind = "scan"
                else:
                    print(f"-> Trang {page_no}/{total}: [TEXT] Trích xuất trực tiếp...")
                    page_md = text_page_to_md(doc, page_index)
                    kind = "text"

                    if ocr_images and big_images:
                        print(f"   -> {len(big_images)} hình lớn, đang OCR vùng hình...")
                        for i, rect in enumerate(big_images, start=1):
                            clip = (rect + (-4, -4, 4, 4)) & page.rect
                            img_md = call_ollama_with_retry(
                                client, model_name, render_png(page, 180, clip=clip), "OCR:",
                                f"Trang {page_no} (Hình {i})", max_retries=max_retries)
                            page_md += f"\n\n> **[Chữ trong hình {i}]**\n>\n" + \
                                "\n".join("> " + l for l in img_md.splitlines())

            except RuntimeError as err:
                print(f"   [BỎ QUA] {err} -> Lần chạy sau sẽ thử lại trang này.")
                failed.append(page_no)
                continue

            # Ghi nhận trang đáng ngờ để kiểm tra tay
            if looks_repetitive(page_md):
                suspicious.append((page_no, "model có vẻ bị lặp dòng"))
            if kind == "text":
                md_len = len(strip_md(page_md))
                if clean_len and md_len < 0.8 * clean_len:
                    suspicious.append((page_no, f"Markdown ít chữ hơn PDF ({md_len}/{clean_len} ký tự)"))
            elif len(strip_md(page_md)) < 20:
                suspicious.append((page_no, "OCR ra rất ít chữ"))

            save_page(cache_dir, page_no, page_md)

        # Ghép file cuối theo đúng thứ tự trang
        parts = []
        missing = []
        for page_no in range(1, total + 1):
            path = page_cache_path(cache_dir, page_no)
            if os.path.exists(path):
                with open(path, encoding="utf-8") as f:
                    body = f.read().strip()
            else:
                missing.append(page_no)
                body = f"> **[LỖI OCR TRANG {page_no}]**: chưa xử lý được, hãy chạy lại script."
            parts.append(f"<!-- Trang {page_no} -->\n{body}")

    tmp = output_md_path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        f.write("\n\n---\n\n".join(parts) + "\n")
    os.replace(tmp, output_md_path)

    # Báo cáo
    print(f"\nHoàn tất! File Markdown: {output_md_path}")
    if missing:
        print(f"[!] {len(missing)} trang chưa xử lý được: {missing} -> chạy lại script để thử lại.")
    if suspicious:
        print(f"[!] {len(suspicious)} trang nên mở PDF ra so lại:")
        for page_no, reason in suspicious:
            print(f"    - Trang {page_no}: {reason}")
    if not missing and not suspicious:
        print("Không phát hiện trang lỗi hay đáng ngờ.")


if __name__ == "__main__":
    pdf_to_markdown("Python code for Artificial Intelligence.pdf", "ket_qua.md", dpi=150)
