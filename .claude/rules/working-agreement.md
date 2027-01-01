# Thỏa thuận làm việc

Những điều cần nhớ ở mọi máy và cả phiên cloud. Claude Code tự đọc file này khi mở phiên.
Lập ngày 01/01/2027.

## Cách trả lời

- Trả lời chủ repo bằng tiếng Việt. Code, comment, commit và PR viết bằng tiếng Anh.
- Độ dài vừa phải: kết quả trước, kèm lý do chính, dùng bảng khi cần so sánh.
- Cần chủ repo quyết định thì hỏi dưới dạng lựa chọn bấm được, đặt phương án đề xuất lên đầu, gộp vào một lần. Chỉ hỏi điều thật sự cần chủ repo quyết.

## Làm việc với repo

- Nhánh, PR, build và phát hành: theo mục "Quy trình làm việc" trong `README.md`. Không push thẳng vào `main`, không force push.
- **Merge:** chủ repo tự merge sau khi check `build` xanh và đã thử trên mạch (theo `README.md`). Claude không tự merge.

## Điều phối và subagent

- Session chính lập kế hoạch, giao việc viết code cho subagent, tự xem diff và kết quả build rồi mới báo xong.
- Câu hỏi, tra cứu nhanh hoặc sửa vài dòng thì session chính tự làm.
- Luôn ghi rõ model khi tạo subagent: viết hoặc sửa code dùng `sonnet`; khảo sát, thiết kế, review, tìm lỗi dùng `opus`. Effort tối đa `medium`.
- Không dùng subagent kiểu `fork`. Subagent không giao tiếp cho subagent khác.

## Ghi nhớ điều mới ở đâu

- **Đúng ở mọi nơi** (quyết định, cách làm việc): ghi vào file này, cho chủ repo xem trước khi commit.
- **Chỉ đúng với một máy** (đường dẫn, phiên bản, công cụ thiếu): ghi vào memory của máy đó.
- Không ghi mật khẩu, token, API key hay dữ liệu cá nhân vào cả hai nơi.
