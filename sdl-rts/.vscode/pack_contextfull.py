import os
import sys
from pathlib import Path
import tree_sitter_cpp as tscpp
from tree_sitter import Language, Parser
# Đảm bảo đã cài: pip install tree-sitter tree-sitter-cpp

CPP_LANGUAGE = Language(tscpp.language()) # Khởi tạo parser C++
parser = Parser(CPP_LANGUAGE)

# Các kiểu cơ bản của C++ và STL phổ biến cần bỏ qua khi tìm định nghĩa
BUILTIN_TYPES = {
    "int", "float", "double", "char", "void", "bool", "long", "short",
    "unsigned", "signed", "size_t", "uint8_t", "uint16_t", "uint32_t",
    "uint64_t", "int8_t", "int16_t", "int32_t", "int64_t", "auto",
    "std", "vector", "string", "map", "unordered_map", "set", "unique_ptr",
    "shared_ptr", "weak_ptr", "optional", "span", "array", "pair", "tuple"
}

CPP_EXTENSIONS = {".cpp", ".cc", ".cxx", ".h", ".hpp", ".hxx"}

class CppContextPacker:
    def __init__(self, project_dir: str):
        self.project_dir = Path(project_dir)
        # Lưu trữ index toàn dự án:
        # types: { "TenClass": [(file_path, code_text), ...] }
        # functions: { "TenHam": [(file_path, signature_text, full_body_text), ...] }
        self.types = {}
        self.functions = {}

    def index_project(self):
        """Quét toàn bộ thư mục để lập chỉ mục các struct/class/enum và hàm."""
        for root, _, files in os.walk(self.project_dir):
            for file in files:
                path = Path(root) / file
                if path.suffix.lower() in CPP_EXTENSIONS:
                    self._parse_file(path)

    def _parse_file(self, path: Path):
        try:
            source_bytes = path.read_bytes()
        except Exception:
            return

        tree = parser.parse(source_bytes)
        rel_path = str(path.relative_to(self.project_dir))
        self._walk_index(tree.root_node, source_bytes, rel_path)

    def _get_text(self, node, source_bytes: bytes) -> str:
        return source_bytes[node.start_byte:node.end_byte].decode("utf-8", errors="replace")

    def _walk_index(self, node, source_bytes: bytes, rel_path: str):
        # 1. Lập chỉ mục struct / class / enum
        if node.type in ("struct_specifier", "class_specifier", "enum_specifier"):
            name_node = node.child_by_field_name("name")
            body_node = node.child_by_field_name("body")
            # Chỉ lấy định nghĩa đầy đủ (có phần thân {...}), bỏ qua forward declaration (struct Foo;)
            if name_node and body_node:
                type_name = self._get_text(name_node, source_bytes)
                full_text = self._get_text(node, source_bytes) + ";"
                self.types.setdefault(type_name, []).append((rel_path, full_text))

        # 2. Lập chỉ mục định nghĩa hàm (có thân hàm)
        elif node.type == "function_definition":
            declarator = node.child_by_field_name("declarator")
            body = node.child_by_field_name("body")
            func_name = self._extract_func_name(declarator, source_bytes)
            if func_name and body:
                # Lấy phần chữ ký (từ đầu node hàm đến trước dấu '{' của body)
                sig_bytes = source_bytes[node.start_byte:body.start_byte].strip()
                signature = sig_bytes.decode("utf-8", errors="replace") + ";"
                full_body = self._get_text(node, source_bytes)
                self.functions.setdefault(func_name, []).append((rel_path, signature, full_body))

        # 3. Lập chỉ mục khai báo hàm trong header (declaration)
        elif node.type == "declaration":
            declarator = node.child_by_field_name("declarator")
            if declarator and "function_declarator" in self._collect_node_types(declarator):
                func_name = self._extract_func_name(declarator, source_bytes)
                if func_name:
                    signature = self._get_text(node, source_bytes).strip()
                    self.functions.setdefault(func_name, []).append((rel_path, signature, ""))

        for child in node.children:
            self._walk_index(child, source_bytes, rel_path)

    def _collect_node_types(self, node) -> set:
        types = {node.type}
        for child in node.children:
            types |= self._collect_node_types(child)
        return types

    def _extract_func_name(self, node, source_bytes: bytes) -> str:
        """Trích xuất tên hàm thuần túy (bỏ qua ClassName:: hoặc con trỏ *)."""
        if not node:
            return ""
        if node.type == "identifier":
            return self._get_text(node, source_bytes)
        if node.type == "field_identifier":
            return self._get_text(node, source_bytes)
        if node.type == "qualified_identifier":
            name_node = node.child_by_field_name("name")
            return self._extract_func_name(name_node, source_bytes)
        if node.type in ("function_declarator", "pointer_declarator", "reference_declarator"):
            decl = node.child_by_field_name("declarator")
            return self._extract_func_name(decl, source_bytes)
        return ""

    def analyze_target_function(self, target_func_name: str):
        """Phân tích hàm A để tìm các kiểu dữ liệu và hàm được gọi bên trong nó."""
        entries = self.functions.get(target_func_name, [])
        # Ưu tiên bản có thân hàm đầy đủ (trong .cpp)
        target_entry = next((e for e in entries if e[2]), None)
        if not target_entry:
            return None

        rel_path, _, target_code = target_entry
        code_bytes = target_code.encode("utf-8")
        tree = parser.parse(code_bytes)

        used_types = set()
        called_funcs = set()

        def walk_target(node):
            # Tìm tên kiểu dữ liệu (tham số, biến cục bộ, kiểu trả về, cast)
            if node.type == "type_identifier":
                t_name = self._get_text(node, code_bytes)
                if t_name not in BUILTIN_TYPES:
                    used_types.add(t_name)

            # Tìm các lời gọi hàm: func(...) hoặc obj->func(...) hoặc obj.func(...)
            elif node.type == "call_expression":
                func_node = node.child_by_field_name("function")
                if func_node:
                    if func_node.type == "identifier":
                        called_funcs.add(self._get_text(func_node, code_bytes))
                    elif func_node.type == "field_expression":
                        field_node = func_node.child_by_field_name("field")
                        if field_node:
                            called_funcs.add(self._get_text(field_node, code_bytes))
                    elif func_node.type == "qualified_identifier":
                        name_node = func_node.child_by_field_name("name")
                        if name_node:
                            called_funcs.add(self._get_text(name_node, code_bytes))

            for child in node.children:
                walk_target(child)

        walk_target(tree.root_node)
        called_funcs.discard(target_func_name)  # Bỏ chính hàm A nếu gọi đệ quy
        return rel_path, target_code, used_types, called_funcs

    def build_prompt_context(self, target_func_name: str, inline_short_funcs_lines: int = 15) -> str:
        """Đóng gói ngữ cảnh tối ưu token để gửi cho Ollama."""
        result = self.analyze_target_function(target_func_name)
        if not result:
            return f"// Không tìm thấy định nghĩa hàm '{target_func_name}' trong {self.project_dir}"

        target_file, target_code, used_types, called_funcs = result
        sections = []

        # 1. Đóng gói định nghĩa Struct / Class / Enum liên quan
        type_blocks = []
        for t_name in sorted(used_types):
            if t_name in self.types:
                # Lấy định nghĩa đầu tiên tìm thấy
                f_path, t_code = self.types[t_name][0]
                type_blocks.append(f"// File: {f_path}\n{t_code}")

        if type_blocks:
            sections.append("### RELATED TYPES (READ-ONLY CONTEXT):\n```cpp\n" + "\n\n".join(type_blocks) + "\n```")

        # 2. Đóng gói chữ ký (hoặc thân hàm ngắn) của các hàm được gọi trong hàm A
        func_blocks = []
        seen_sigs = set()
        for f_name in sorted(called_funcs):
            if f_name in self.functions:
                for f_path, sig, body in self.functions[f_name]:
                    # Nếu hàm ngắn (<= 15 dòng) và có thân hàm, lấy luôn thân hàm để AI hiểu logic
                    if body and len(body.splitlines()) <= inline_short_funcs_lines:
                        item = f"// File: {f_path}\n{body}"
                    else:
                        item = f"// File: {f_path}\n{sig}"

                    if item not in seen_sigs:
                        seen_sigs.add(item)
                        func_blocks.append(item)
                        break  # Lấy 1 đại diện chính để tiết kiệm token

        if func_blocks:
            sections.append("### CALLED FUNCTIONS (READ-ONLY CONTEXT):\n```cpp\n" + "\n\n".join(func_blocks) + "\n```")

        # 3. Hàm mục tiêu (Hàm A) đặt ở cuối cùng để model tập trung xử lý
        sections.append(f"### TARGET FUNCTION TO MODIFY (File: {target_file})\n```cpp\n{target_code}\n```")

        final_prompt = "\n\n".join(sections)
        approx_tokens = len(final_prompt) // 4
        header_info = f"// [Context Packed: {len(type_blocks)} types, {len(func_blocks)} functions | ~{approx_tokens} tokens]\n\n"
        print(header_info)  # In ra thông tin tổng quan để biết số lượng types/functions và ước lượng token
        prePrompt = f"""You are a strict C++ refactoring and implementation assistant. Modify or complete ONLY the target function provided below based on the user's instruction.

### STRICT CONSTRAINTS:
1. DO NOT rename any existing variables, parameters, struct/class members, or function names.
2. DO NOT change the target function's signature (return type, name, parameters, constness).
3. USE ONLY the types, member fields, and helper functions defined in the `RELATED TYPES` and `CALLED FUNCTIONS` sections below. Do not hallucinate undeclared methods or fields.
4. Keep existing headers, macros, and coding style intact.
5. Output ONLY the complete updated C++ code of the target function inside a single ```cpp code block. Do not include explanations, apologies, or unchanged helper code.\n"""
        return prePrompt + final_prompt


if __name__ == "__main__":
    # Cách dùng: python pack_context.py <thu_muc_src> <ten_ham_A>
    if len(sys.argv) < 3:
        print("Cach dung: python pack_context.py <duong_dan_project> <ten_ham>")
        sys.exit(1)

    project_path = sys.argv[1]
    function_name = sys.argv[2]

    packer = CppContextPacker(project_path)
    packer.index_project()
    context_output = packer.build_prompt_context(function_name)

    # Lưu ra file prompt.txt để copy hoặc gửi API Ollama
    file_path = ".vscode/packed_prompt.md"
    Path(file_path).write_text(context_output, encoding="utf-8")

    # 1. Đọc và lọc bỏ các dòng trống
    with open(file_path, "r", encoding="utf-8") as f:
        non_empty_lines = [line for line in f if line.strip()]

    # 2. Ghi đè lại các dòng có nội dung vào file
    with open(file_path, "w", encoding="utf-8") as f:
        f.writelines(non_empty_lines)