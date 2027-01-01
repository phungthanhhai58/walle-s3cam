# Wall-E S3 CAM — firmware & bộ cài web

Firmware cho robot Wall-E tự làm trên **ESP32-S3 WROOM N16R8 CAM**, dựa trên
[xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) (MIT) với một board riêng `walle-s3cam`.
Mỗi lần đẩy code lên GitHub, GitHub Actions tự build firmware và cập nhật trang cài web
(GitHub Pages) để nạp firmware trực tiếp từ trình duyệt.

## Liên kết nhanh

| | |
|---|---|
| 🔌 **Cài firmware qua trình duyệt** | https://phungthanhhai58.github.io/walle-s3cam/ |
| 🧭 **Sơ đồ đấu dây, bảng chân, nguồn, các bước** | https://claude.ai/artifact/SyoTUu31F4sbs2nmSCsPwU (bản trong repo: [`site/wiring.html`](site/wiring.html)) |
| 📦 **Tải file `.bin` các phiên bản** | https://github.com/phungthanhhai58/walle-s3cam/releases |
| 🛠️ **Bản build của từng PR** | tab **Actions** → chọn lần chạy → mục *Artifacts* |

Phần cứng: OV3660 · màn ST7789 1.54" 240×240 · micro INMP441 · ampli MAX98357A · Mini L298N + 2 động cơ.

## Cấu trúc

| Đường dẫn | Nội dung |
|---|---|
| `board/walle-s3cam/` | Board Xiaozhi: `config.h` (chân GPIO), `motor_controller.h`, `walle_s3cam_board.cc`, `config.json` |
| `board/walle-s3cam/eye_*` | Mắt LED động thay cho emoji: `eye_renderer` (vẽ, C++ thuần, chạy được trên PC), `eye_display` (gắn vào màn hình Xiaozhi) |
| `scripts/apply_board.py` | Chép board vào bản xiaozhi-esp32 và đăng ký vào Kconfig/CMake |
| `scripts/make_manifest.py` | Tạo `manifest.json` (ESP Web Tools) và `firmware/info.json` |
| `site/` | Trang cài web + sơ đồ đấu dây + bản thiết kế thân robot và dock sạc không dây (`design.html`) |
| `XIAOZHI_REF` | Commit xiaozhi-esp32 được dùng để build (cố định để build ổn định) |
| `LANGUAGE` | Ngôn ngữ firmware (`vi-VN`) |
| `.github/workflows/build.yml` | PR → build kiểm tra; `main` → build + đăng trang; tag `v*` → thêm GitHub Release kèm `.bin` |
| `.github/rulesets/main-protection.json` | Quy tắc bảo vệ `main` để import vào GitHub |
| `.github/CODEOWNERS`, mẫu PR/issue, `dependabot.yml` | Quy trình review, báo lỗi, tự cập nhật phiên bản Actions |
| `.github/workflows/dependabot-automerge.yml` | Tự merge PR của Dependabot khi build xanh (PR code vẫn do chủ repo merge) |

## Thiết lập GitHub (một lần, làm trên giao diện web)

1. **Bật trang cài:** Settings → Pages → Build and deployment → Source: **GitHub Actions**.
2. **Cho phép tag đăng trang:** Settings → Environments → `github-pages` → Deployment branches and tags →
   Add deployment branch or tag rule → loại **Tag**, mẫu `v*`.
3. **Bảo vệ nhánh `main`:** Settings → Rules → Rulesets → New ruleset → **Import a ruleset** →
   chọn file `.github/rulesets/main-protection.json` → Create. Quy tắc này:
   - cấm đẩy thẳng lên `main`, cấm force-push và cấm xoá nhánh;
   - mọi thay đổi phải qua Pull Request, merge kiểu *squash*, lịch sử thẳng;
   - check `build` phải xanh mới merge được;
   - chỉ vai trò **Admin** (chủ repo) được merge vượt check khi cần — không ai được bỏ qua bước PR.
4. **Cách merge:** Settings → General → Pull Requests: chỉ bật *Allow squash merging*,
   bật *Automatically delete head branches*.
5. **Tự merge PR của Dependabot:** Settings → General → Pull Requests → bật *Allow auto-merge*.
6. **Bảo mật:** Settings → Advanced Security: bật *Dependabot alerts*, *Secret scanning* và *Push protection*.
7. **Giữ quyền merge cho riêng bạn:** không thêm ai làm collaborator có quyền Write trở lên.
   Người khác muốn đóng góp thì fork và mở PR; chỉ bạn merge được.

Trang cài sẽ ở `https://phungthanhhai58.github.io/walle-s3cam/`.

## Quy trình làm việc

1. Tạo nhánh mới từ `main`, sửa code, đẩy nhánh lên.
2. Mở Pull Request vào `main` → GitHub Actions build firmware (check `build`).
   File `.bin` của PR nằm ở mục **Artifacts** trong lần chạy, để nạp thử trước khi merge.
3. Build xanh và đã thử trên mạch → bạn bấm **Squash and merge**.
4. Sau khi merge, trang cài tự cập nhật bản mới.

## Phát hành phiên bản

```bash
git tag v1.0.0
git push origin v1.0.0
```

Trang cài hiển thị `v1.0.0`, đồng thời tạo GitHub Release đính kèm `walle-s3cam.bin`.
Đẩy lên `main` không kèm tag thì phiên bản hiển thị dạng `dev-<commit>`.

## Đổi cấu hình thường gặp

- **Màn 7 chân (không CS):** trong `config.h` đặt `DISPLAY_CS_PIN GPIO_NUM_NC` và `DISPLAY_SPI_MODE 3`.
- **Bánh quay ngược:** đổi `MOTOR_LEFT_DIR` / `MOTOR_RIGHT_DIR` thành `-1`.
- **Màu / hình dáng mắt:** phần đầu file `board/walle-s3cam/eye_renderer.cc` (các màu `kTop`, `kBottom`, `kGlow`, `kPupil` và bảng `kExpressions`).
- **Ảnh camera lộn / lật gương:** `camera_vflip` / `camera_hmirror` trong `board/walle-s3cam/config.json`.
- **Cập nhật Xiaozhi:** sửa commit trong `XIAOZHI_REF`, đẩy lên và xem build có lỗi không.

## Build trên máy

Cần ESP-IDF `release/v6.1` (tối thiểu v6.0.1).

```bash
git clone https://github.com/78/xiaozhi-esp32.git xz
git -C xz checkout $(cat XIAOZHI_REF)
python scripts/apply_board.py xz
cd xz
python scripts/build.py walle-s3cam --language vi-VN --wake-word wn9_hiwalle_tts2
idf.py -p COM5 flash monitor     # thay COM5 bằng cổng của bạn
```

## Giấy phép

Mã board viết lại từ `bread-compact-wifi-s3cam` của xiaozhi-esp32 (MIT License,
© Shenzhen Xinzhi Future Technology Co., Ltd. và các cộng tác viên).
