import os
import re
import time
import pymupdf
import ollama

def get_completed_pages(output_md_path):
    """Kiểm tra file kết quả đã có để tìm các trang đã xử lý xong."""
    if not os.path.exists(output_md_path):
        return set()
    with open(output_md_path, "r", encoding="utf-8") as f:
        content = f.read()
    return {int(m) for m in re.findall(r"<!-- PAGE_DONE: (\d+) -->", content)}

def is_text_page(page, min_chars=50):
    """Kiểm tra trang có sẵn lớp text đáng tin cậy hay là trang scan."""
    text = page.get_text("text").strip()
    clean_len = len(re.sub(r"\s+", "", text))
    if clean_len >= min_chars:
        return True, text
    return False, ""

def call_ollama_with_retry(
    client,
    model_name,
    img_bytes,
    prompt,
    label,
    max_retries=3,
    retry_delay=5
):
    """Gửi ảnh sang Ollama với prompt tùy chọn (OCR: hoặc Table Recognition:) kèm retry."""
    for attempt in range(1, max_retries + 1):
        try:
            response = client.chat(
                model=model_name,
                messages=[
                    {
                        "role": "user",
                        "content": prompt,
                        "images": [img_bytes]
                    }
                ],
                options={
                    "temperature": 0.0,
                    "num_ctx": 8192
                }
            )
            return response["message"]["content"]

        except Exception as e:
            print(f"   [Cảnh báo] {label} lỗi ở lần thử {attempt}/{max_retries}: {e}")
            if attempt < max_retries:
                wait_time = retry_delay * attempt
                print(f"   -> Đợi {wait_time} giây trước khi thử lại...")
                time.sleep(wait_time)
            else:
                raise RuntimeError(f"{label} thất bại sau {max_retries} lần thử.") from e

def process_scan_page(client, model_name, page, current_page, dpi=150, max_retries=3):
    """
    Xử lý trang ảnh/scan:
    1. Render toàn trang ở dpi=150 cho nhẹ CPU.
    2. Dò tìm vùng bảng (nếu có) và cắt riêng gửi qua prompt 'Table Recognition:'.
    """
    # 1. Đọc nội dung tổng thể của trang ở DPI=150
    pix = page.get_pixmap(dpi=dpi)
    img_bytes = pix.tobytes("png")
    page_md = call_ollama_with_retry(
        client=client,
        model_name=model_name,
        img_bytes=img_bytes,
        prompt="OCR:",
        label=f"Trang {current_page} (Toàn trang)",
        max_retries=max_retries
    )

    # 2. Tách riêng các vùng bảng có khung kẻ để nhận diện chuẩn cột/hàng
    tables = page.find_tables().tables
    if tables:
        print(f"   -> Phát hiện {len(tables)} bảng ở trang {current_page}, đang cắt vùng bảng...")
        table_blocks = []
        for idx, table in enumerate(tables, start=1):
            # Mở rộng khung cắt thêm 6pt để không bị mất viền bảng
            rect = pymupdf.Rect(table.bbox) + (-6, -6, 6, 6)
            rect.intersect(page.rect)  # Đảm bảo không vượt quá kích thước trang

            # Cắt riêng vùng bảng ở dpi=180 (vùng nhỏ nên nhẹ CPU nhưng chữ số trong bảng rất nét)
            table_pix = page.get_pixmap(dpi=180, clip=rect)
            table_bytes = table_pix.tobytes("png")

            table_md = call_ollama_with_retry(
                client=client,
                model_name=model_name,
                img_bytes=table_bytes,
                prompt="Table Recognition:",
                label=f"Trang {current_page} (Bảng {idx})",
                max_retries=max_retries
            )
            table_blocks.append(f"### Bảng {idx} (Trang {current_page})\n{table_md}")

        page_md += "\n\n" + "\n\n".join(table_blocks)

    return page_md

def pdf_to_markdown(
    pdf_path,
    output_md_path,
    model_name="hf.co/PaddlePaddle/PaddleOCR-VL-1.8-GGUF",
    dpi=150,
    min_chars=50,
    timeout_seconds=300.0,
    max_retries=3
):
    completed_pages = get_completed_pages(output_md_path)
    client = ollama.Client(timeout=timeout_seconds)

    with pymupdf.open(pdf_path) as doc:
        total_pages = len(doc)
        print(f"Đang xử lý {total_pages} trang từ file: {pdf_path} (DPI={dpi})...")
        if completed_pages:
            print(f"Phát hiện đã hoàn thành {len(completed_pages)} trang trước đó. Sẽ bỏ qua.")

        with open(output_md_path, "a", encoding="utf-8") as f:
            for page_num, page in enumerate(doc):
                current_page = page_num + 1

                if current_page in completed_pages:
                    continue

                has_text, extracted_text = is_text_page(page, min_chars=min_chars)

                if has_text:
                    print(f"-> Trang {current_page}/{total_pages}: [TEXT] Trích xuất trực tiếp...")
                    page_md = extracted_text
                else:
                    print(f"-> Trang {current_page}/{total_pages}: [SCAN] Đang chạy OCR qua Ollama (DPI={dpi})...")
                    try:
                        page_md = process_scan_page(
                            client=client,
                            model_name=model_name,
                            page=page,
                            current_page=current_page,
                            dpi=dpi,
                            max_retries=max_retries
                        )
                    except RuntimeError as err:
                        print(f"   [BỎ QUA] {err}")
                        page_md = f"> **[LỖI OCR TRANG {current_page}]**: Không thể xử lý sau {max_retries} lần thử."

                if f.tell() > 0:
                    f.write("\n\n---\n\n")

                f.write(f"<!-- PAGE_DONE: {current_page} -->\n{page_md}\n")
                f.flush()

    print(f"Hoàn tất! File Markdown đã được lưu tại: {output_md_path}")

if __name__ == "__main__":
    pdf_to_markdown("Mastering Model Context Protocol (MCP).pdf", "ket_qua.md", dpi=150)
