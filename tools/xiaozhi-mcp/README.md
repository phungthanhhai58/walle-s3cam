# Xiaozhi Cloud MCP – bước kiểm tra kết nối đầu tiên

Thư mục này chuẩn bị **Giai đoạn 1: xác minh MCP Endpoint của Agent Xiaozhi Cloud** trước khi viết công cụ điều khiển Wall-E.

> Đây là bài kiểm tra kết nối bằng calculator theo tài liệu Xiaozhi. Nó **chưa điều khiển ESP32**, chưa tạo Web App chat và không yêu cầu thay firmware.

## Điều kiện

- Windows 10/11, PowerShell.
- Python 3.12.
- Git.
- Wall-E đã hoạt động và đang gắn với Agent trong Xiaozhi Console.
- MCP Endpoint lấy từ đúng Agent đó.

## Chạy nhanh trên Windows

1. Mở PowerShell tại thư mục gốc repo.
2. Chạy:

   ```powershell
   .\tools\xiaozhi-mcp\run.ps1
   ```

3. Dán MCP Endpoint khi script hỏi. Endpoint chỉ được lưu trong biến môi trường của tiến trình PowerShell hiện tại, không ghi vào file.
4. Script tải bridge mẫu từ repository chính thức `78/mcp-calculator` tại commit cố định `c537f71d61fd73b47d6c8955b5df6d3721acf4e4`, tạo virtual environment, cài dependencies và chạy MCP server calculator.
5. Giữ cửa sổ PowerShell mở để bridge duy trì kết nối.

Nếu đã có endpoint trong biến môi trường của phiên PowerShell, script sẽ dùng biến đó và không hỏi lại:

```powershell
$env:MCP_ENDPOINT = 'wss://api.xiaozhi.me/mcp/?token=...'
.\tools\xiaozhi-mcp\run.ps1
```

Không commit endpoint, không gửi token qua chat, screenshot hoặc log. Nếu endpoint bị lộ, hãy tạo endpoint/token mới theo cơ chế của Xiaozhi.

## Xác minh trong Xiaozhi Console

1. Mở cấu hình **đúng Agent** đang được Wall-E sử dụng.
2. Mở **Extensions → MCP Endpoint**, bấm nút refresh.
3. Xác nhận trạng thái kết nối và danh sách công cụ có `add_numbers`.
4. Nói với Wall-E: **“Hãy dùng công cụ cộng hai số 37 và 58.”**
5. Kết quả phải là **95**. Kiểm tra cả log bridge và lịch sử/call record trong Console để chắc chắn công cụ thực sự được gọi; câu trả lời 95 do LLM tự tính không được tính là test thành công.

## Nếu lỗi

- `Python 3.12 was not found`: cài Python 3.12 và Git, sau đó mở PowerShell mới.
- `MCP_ENDPOINT is empty`: chạy script lại và dán endpoint đầy đủ.
- WebSocket/authentication lỗi: kiểm tra endpoint có thuộc đúng Agent và còn hợp lệ không. Không gửi endpoint thật cho người khác để debug.
- Connected nhưng không thấy `add_numbers`: xem lỗi tiến trình con trong PowerShell, sau đó refresh Console.
- Tool xuất hiện nhưng Agent không gọi: yêu cầu rõ “dùng công cụ add_numbers”, kiểm tra tool call trong lịch sử hội thoại.

## Sau khi test thành công

Khi calculator được phát hiện và gọi thành công, bước tiếp theo mới là thay calculator bằng MCP tools cho Wall-E.

Lưu ý kiến trúc: MCP Endpoint cho phép **Agent gọi các công cụ bên ngoài**. Nó không tự tạo API để Web App gửi tin nhắn vào phiên chat của Agent. Để điều khiển robot thật, các MCP tools còn cần một kênh backend an toàn giao tiếp với ESP32; firmware hiện tại chưa được thay đổi ở bước này.

## Tài liệu

- [Xiaozhi MCP Quickstart](https://docs.xiaozhi.me/en/mcp/quickstart.html)
- [Upstream bridge repository](https://github.com/78/mcp-calculator)
