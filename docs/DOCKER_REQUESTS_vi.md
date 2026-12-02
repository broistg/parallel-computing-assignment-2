# Đề nghị sửa cho nhánh Docker (`dangnhh`) và cách chạy lần cuối

Gửi: thành viên đã chạy thí nghiệm bằng Docker (máy Windows i7-14700 và máy Mac M3). Nội dung dựa trên việc đọc nhánh `dangnhh` ngày 28/11. Mức ảnh hưởng: **Cao** = làm số liệu sai hoặc không dùng được; **Vừa** = làm nhiễu hoặc khó tái lập; **Thấp** = gọn gàng.

## A. Phải làm trước lần chạy cuối

| # | Việc cần làm | Vì sao, ảnh hưởng tới thí nghiệm | Mức |
|---|---|---|---|
| 1 | Đặt id nền tảng riêng cho từng máy, ví dụ `win-docker-i7` và `m3-docker`. Không dùng chung `docker`. | Hai máy cùng id sẽ ghi đè `results/platform_docker.json` và trộn CSV trong `results/docker/`; phân tích gom theo id nên số của hai máy bị lẫn. | Cao |
| 2 | Chạy lần cuối đúng giao thức: mặc định 10 lần lặp, đủ các stage `main,fine,optimistic,vector,vector-plain,window-sweep,window-threads,analyze`, KHÔNG dùng `--reps 3`, không bỏ stage. Thư mục kết quả trống, từ một tag duy nhất (nhóm sẽ báo tag). | `--reps 3` làm trung vị và IQR kém tin cậy; bỏ `window-sweep` và `vector-plain` làm mất các bảng báo cáo cần (quét tham số cửa sổ, danh sách thường trên vector). Số lấy từ nhiều commit khác nhau thì không so được. | Cao |
| 3 | Cập nhật code mới nhất của `main` (lấy `main`, chỉ giữ lại các file Docker) rồi `docker compose build --no-cache`. | Nhánh dựa trên code cũ: `win_opt_ttas` chưa có thao tác lô (số đo cũ không dùng được), vẫn còn mã Windows native. Compose chỉ mount `tools/`, còn `src/` và `include/` nằm trong image, nên pull code mới mà không build lại image sẽ chạy nhị phân cũ trong khi script mới: kết quả sai mà không báo lỗi. | Cao |
| 4 | Máy Mac: build image cho arm64 (`docker build --platform linux/arm64 ...`) và kiểm tra `docker run --rm concurrent-astar uname -m` in `aarch64`; mở `platform_<id>.json` kiểm tra `"machine": "aarch64"`. | Nếu image là amd64 chạy giả lập (Rosetta/QEMU) thì thời gian đo là của giả lập, vô giá trị, và không kiểm tra được mô hình bộ nhớ ARM, vốn là lý do chạy trên M3. | Cao (nếu sai) |
| 5 | Giữ `.git` trong container hoặc truyền mô tả commit vào: ví dụ bỏ `.git` khỏi `.dockerignore` và mount repo, hoặc thêm `--build-arg GIT_DESCRIBE=$(git describe --always --dirty --tags)` rồi đưa vào biến môi trường mà `run_experiments.py` đọc. | `.dockerignore` loại `.git`, nên manifest ghi commit/describe rỗng. Quy trình nộp yêu cầu mọi số đến từ một tag và ghi `git describe`; thiếu thì không chứng minh được. | Vừa |
| 6 | Cấp tài nguyên đủ: Windows `.wslconfig` `memory=16GB` (hoặc nhiều hơn); Mac: Docker Desktop memory ≥ 8 GB, CPUs = tất cả. Không đặt `cpuset`/giới hạn CPU khác máy. Ghi các giá trị này vào ghi chú máy. | Tìm kiếm vector với `win_opt_ttas` dùng gần 1 GB đỉnh cộng đồ thị; bị OOM kill sẽ hiện thành lỗi hoặc timeout giả. Giới hạn CPU khác nhau làm số luồng đo không còn nghĩa. | Vừa |
| 7 | Điều kiện máy: cắm điện, Windows power plan High performance, tắt sleep, đóng ứng dụng khác và container khác, để máy rảnh trong lúc đo. | Nhiễu giữa các lần lặp lớn (đã thấy heap dao động 1.273-1.788 ms giữa các lần chạy trên máy Ryzen). | Vừa |

## B. Cần ghi lại để diễn giải đúng số liệu (không sửa mã nhóm đã làm)

* **Windows i7-14700 là CPU lai** (8 lõi P và 12 lõi E, 28 luồng). WSL2 che topology và báo 14 lõi, mỗi lõi 2 luồng, nên `inspect_platform.py` ghi "14 lõi vật lý" sai. Ghim luồng chỉ ghim vào vCPU của máy ảo; lõi P hay E do Windows quyết định. Vì vậy cấu hình T14 không đảm bảo một luồng mỗi lõi vật lý. Ảnh hưởng: phần phân tích hiệu suất và "tại số lõi vật lý" phải ghi chú; số luồng vượt 8 có thể đi qua lõi E. Việc cần làm: gửi cho nhóm kết quả `lscpu -e` trong WSL, và dòng "Cores / Logical Processors" từ Windows (`Get-CimInstance Win32_Processor`); nhóm sẽ sửa `inspect_platform.py` cho phép nhập tay số lõi và thứ tự ghim.
* **Máy Mac:** Docker chạy Linux aarch64 trong máy ảo, không phải macOS. Báo cáo sẽ ghi "Linux aarch64 trong Docker trên M3"; nhánh macOS của mã (`ru_maxrss` tính bằng byte, không ghim) không được chạy. Lõi P/E của M3 cũng do macOS điều phối.
* Cả hai máy là **máy ảo** như máy Ryzen (WSL2), nên số liệu giữa ba máy so sánh được về loại, nhưng không so tuyệt đối.

## C. Khi merge nhánh vào `main`

| # | Việc cần làm | Vì sao | Mức |
|---|---|---|---|
| 8 | Chỉ merge `Dockerfile`, `docker-compose.yml`, `.dockerignore`, `docs/DOCKER.md`. Không merge `results/` (khoảng 595 nghìn dòng CSV) và không merge các thay đổi `tools/` cũ. | Nhánh dựa trên `main` cũ nên xung đột với `experiment.py`, `analyze.py`, `make_report_figures.py`, `opt_diag.py`. CSV thô làm repo nặng và zip nộp có giới hạn dung lượng chưa rõ. | Vừa |
| 9 | Sửa `docs/DOCKER.md`: bỏ câu "for report numbers prefer a dedicated Linux/WSL2 machine" (số báo cáo của hai máy này chính là từ Docker) và bỏ ý "Windows không cần WSL" (nhóm đã bỏ Windows native; Docker Desktop dùng WSL2). Thay bằng mục lưu ý ở phần B. | Tài liệu mâu thuẫn với quyết định của nhóm. | Thấp |
| 10 | Thêm `Dockerfile` và `docker-compose.yml` vào danh sách file của `tools/make_submission.py` (nhóm sẽ làm cùng lượt). | Để zip nộp tái lập được môi trường chạy. | Thấp |

## D0. Dữ liệu cần gửi NGAY (để nhóm sửa `inspect_platform.py`; mỗi mục chạy vài giây)

**Máy Windows (i7-14700):**
1. Trong container hoặc WSL: `lscpu -e` (gửi toàn bộ đầu ra) và `lscpu | head -30`.
2. Trên Windows, PowerShell: `Get-CimInstance Win32_Processor | Select Name,NumberOfCores,NumberOfLogicalProcessors`.
3. Nội dung file `%UserProfile%\.wslconfig` (processors, memory; nếu chưa có file thì ghi "không có") và giá trị Docker Desktop: Settings > Resources (CPUs, Memory).
4. `docker run --rm concurrent-astar nproc` và `docker run --rm concurrent-astar free -g`.

**Máy Mac (M3):** chạy các lệnh này trên macOS (ngoài Docker), vì trong container không đọc được:
1. `sysctl -n machdep.cpu.brand_string hw.physicalcpu hw.logicalcpu hw.perflevel0.physicalcpu hw.perflevel1.physicalcpu hw.memsize`.
2. Docker Desktop: Settings > Resources (CPUs, Memory), và loại ảo hóa đang dùng (Apple Virtualization hay QEMU).
3. Trong container: `docker run --rm concurrent-astar uname -m` (phải ra `aarch64`) và `nproc`.
4. Máy Mac đã chạy `inspect` trong container chưa? Nếu rồi, gửi `results/platform_<id>.json` của Mac.

## D. Gửi lại sau lần chạy cuối

`results/<id>/analysis/`, `results/<id>/alt/alt_summary.md` (stage `alt` của lần chạy cuối; chạy trong container build lại từ tag, mất khoảng 10-15 phút, bảng landmark được tính lúc khởi động nên cần bộ nhớ như các stage vector), `report/generated/<id>/`, `results/platform_<id>.json`, `git describe` in ra, và giá trị Docker/WSL (memory, CPUs). Không gửi CSV thô trừ khi được hỏi.
