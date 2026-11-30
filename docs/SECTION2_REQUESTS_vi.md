# Đề nghị chỉnh sửa cho phần Section 2 (`ex2/`): test, benchmark và cách nối vào dự án

Đối tượng: thành viên làm Section 2. Căn cứ: nhánh `main` tại commit `f551c18` (đã gồm merge ALT và hai commit `test correctness ex2`, `benchmark ex2`). Tôi đã biên dịch và chạy `ex2/src/main.cpp` và `ex2/src/benchmark.cpp` trên một máy 2 nhân. Mỗi mục dưới đây ghi rõ việc cần làm, lý do, và mức độ.

Mức độ: **BẮT BUỘC** = phải xong trước freeze, nếu không sẽ làm sai kết quả test hoặc số liệu báo cáo. **NÊN** = làm nếu còn thời gian, làm tăng chất lượng phần đánh giá. **HỎI** = cần bạn trả lời, chưa phải yêu cầu.

Quy tắc chung: chỉ sửa `ex2/`, thêm một khối vào `Makefile` và một khối vào `CMakeLists.txt`, và phần Section 2 trong `README.md`. Không sửa `include/astar/*`, `src/*`, `tests/test_astar.cpp`, `tests/test_pareto.cpp`, `registry.h`. Tạo nhánh mới từ `main` hiện tại. Trước khi gửi: `make test` và `make test-tsan` đều xanh.

---

## A. Chương trình test `ex2/src/main.cpp` (BẮT BUỘC)

### A1. Chế độ `fine`, `optimistic`, `both` chạy sai list
**Hiện tượng.** Biến `choice` chỉ được gán khi nhập qua stdin. Khi chạy `ex2_list fine`, `ex2_list optimistic` hoặc `ex2_list both` thì `choice = 0`, `make_list(0)` trả về list Optimistic. Kết quả: `ex2_list fine` thực chất test Optimistic, `ex2_list both` chỉ test Optimistic một lần, và list Fine-grained không được test lần nào trong `make test`, `run_tests.sh` (dòng `./build/ex2_list both`) và `make test-tsan`.
**Lý do.** Bộ test là bằng chứng độ đúng của Section 2 trong báo cáo (thang tin cậy L3, và yêu cầu chạy trên cả ba nền tảng). Hiện bằng chứng đó thiếu một nửa.
**Cách sửa gợi ý.** Gom bốn test thành một hàm chạy theo list và gọi nó cho từng list:
```cpp
static bool run_suite(int choice, const char* label) {
    std::cout << "===" << label << "===\n";
    bool ok = true;
    ok &= report(test_correctness_sequential(choice),      "Test 1: ...");
    ok &= report(test_correctness_disjoint(choice),        "Test 2: ...");
    ok &= report(test_correctness_high_contention(choice), "Test 3: ...");
    ok &= report(test_correctness_deadlock(choice),        "Test 4: ...");
    return ok;
}
// main: bool ok = true;
//   if (mode == "fine"       || mode == "both") ok &= run_suite(1, "Fine-grained");
//   if (mode == "optimistic" || mode == "both") ok &= run_suite(2, "Optimistic");
//   return ok ? 0 : 1;
```
(`report` in `[PASS]`/`[FAIL]` và trả về kết quả.) Chế độ nhập qua stdin vẫn giữ: sau khi chọn thì gọi `run_suite(choice, ...)`.

### A2. Test 1 đến 3 không thể làm chương trình thất bại
**Hiện tượng.** Mỗi test đặt `failures = 0` ở đầu hàm. Dòng cuối của `main` in "ALL EX2 CHECKS PASSED" và quyết định mã thoát dựa trên `failures`, tức là giá trị còn lại sau test cuối (deadlock), mà test này không tăng `failures` và luôn trả `true`. Vì vậy mã thoát luôn là 0 dù test 1, 2 hoặc 3 in `[FAIL]`.
**Lý do.** `make test` và `run_tests.sh` chỉ nhìn mã thoát. Một list sai vẫn cho test xanh, tức là test không phát hiện lỗi.
**Cách sửa.** Dùng giá trị trả về của từng test như trong A1 (mã thoát = 0 chỉ khi tất cả `true`). Không đặt lại `failures` giữa các test, hoặc bỏ hẳn biến toàn cục và để mỗi test tự đếm.
**Kiểm tra sau khi sửa (nên ghi vào `ex2/README.md`).** Cố ý làm hỏng một list (ví dụ cho `remove` luôn trả `true`, hoặc bỏ một khóa trong Optimistic) và xác nhận chương trình thoát với mã 1 và in `[FAIL]` đúng test. Chỉ khi test bắt được lỗi cố ý thì mới tin được khi nó báo xanh.

### A3. `CHECK` được gọi từ nhiều luồng nhưng `failures` là `int` thường
Đổi thành `std::atomic<int>` (hoặc đếm cục bộ trong mỗi luồng rồi cộng sau `join`). **Lý do:** khi một test thật sự thất bại, nhiều luồng cùng tăng `failures` là data race. Nó làm TSan báo lỗi không liên quan đến list và có thể làm mất lần đếm.

### A4. Test deadlock phải kiểm tra thêm cấu trúc
Sau khi bốn luồng kết thúc, gọi `list->validateStructure(1)` (list còn đúng phần tử 5) và trả về kết quả. **Lý do:** hiện test chỉ xác nhận "không treo trong 5 giây"; nó vẫn xanh nếu list bị hỏng cấu trúc (mất node, vòng, sai thứ tự). Cũng nên thay `std::abort()` bằng cách in lỗi, trả `false` rồi thoát, vì `abort` làm mất kết quả các test còn lại và không in tổng kết.

### A5. Hai kiểm tra cũ bị mất, nên đưa lại thành một test nhỏ
Bản cũ kiểm tra hai điều mà bản mới không còn: (a) `add`, `remove`, `contains` từ chối khóa lính canh trên một list đang dùng, và (b) khóa 0 và 50 vẫn là khóa bình thường (`add(0)`, `add(50)` thành công, `contains(50)`, `remove(50)`). Hiện chỉ còn kiểm tra `add/remove` ở `kKeyMin`, `kKeyMax` trong test 1, và không có kiểm tra `contains(kKeyMin)`. **Lý do:** khóa lính canh là điểm dễ sai nhất của các list có lính canh (xóa nhầm lính canh làm vỡ list).

### A6. Chỉnh thông báo bị đảo
Trong test 1: "không được xóa Node tail" đi với `kKeyMin` và "không được xóa Node head" đi với `kKeyMax`, nhưng `kKeyMin` là lính canh đầu (head). Sửa cho đúng để khi lỗi xảy ra thì thông báo chỉ đúng chỗ.

---

## B. Benchmark `ex2/src/benchmark.cpp`

### B1. Nhãn "Optimistic (+Backoff)" sai (BẮT BUỘC)
`OptimisticStrategy` không cài backoff (thử lại ngay khi validate thất bại). Nhóm đã ghi backoff là việc "chưa làm" trong `TASKS.md`. **Lý do:** nhãn này sẽ vào bảng báo cáo. Đổi thành "Optimistic". (Nếu bạn muốn đo cả bản có backoff thì phải cài nó như một chiến thuật riêng và đặt tên khác; đó là tùy chọn.)

### B2. Nối benchmark vào build (BẮT BUỘC)
Thêm target `ex2_bench` vào `Makefile` (cùng kiểu với `ex2_list`: phụ thuộc `ex2/src/*.h`, `ex2/src/strategies/*.h`, cờ `-O2 -pthread`) và `add_executable(ex2_bench ex2/src/benchmark.cpp)` vào `CMakeLists.txt`, thêm vào vòng `foreach` cấu hình chung. Không đưa nó vào `make test` (chạy lâu). **Lý do:** bản nộp được dựng và kiểm tra bằng `make_submission.py --verify`; benchmark không có trong build nên người chấm không chạy được, và ba máy không dựng được binary bằng lệnh chuẩn.

### B3. Lặp lại và thống kê (BẮT BUỘC cho số liệu báo cáo)
Mỗi cấu hình (chiến thuật x số luồng x kịch bản) chạy **1 lần khởi động rồi 10 lần đo**, mỗi lần tạo list mới, báo trung vị và khoảng tứ phân vị (hoặc min và max) của thời gian. **Lý do:** hiện mỗi ô chỉ đo một lần. Trên máy Ryzen của nhóm, lặp lại cùng một cấu hình lệch nhau 10–20%, và nhóm đã chọn giao thức "10 + 1 khởi động, trung vị và IQR" cho Assignment 1 và các benchmark A*. Một lần chạy không đủ để nói list nào nhanh hơn khi chênh lệch nhỏ.

### B4. Số luồng, tham số dòng lệnh và định danh nền tảng (BẮT BUỘC)
Thay mảng cứng `{1, 2, 4, 8}` bằng tùy chọn và đọc từ dòng lệnh: `--threads 1,2,4,6,12`, `--ops`, `--keys`, `--read-pct`, `--reps`, `--platform <id>`, `--out <file.csv>`. Mặc định có thể giữ giá trị hiện tại. **Lý do:** ba máy có số nhân khác nhau (6 nhân vật lý, 12 luồng trên Ryzen; Apple M3 có 4 nhân hiệu năng + 4 nhân tiết kiệm). Danh sách luồng đúng nằm trong `results/platform_<id>.json` (`suggested_thread_counts`) và `tools/experiment.py` sẽ truyền nó vào. Số luồng vượt quá nhân vật lý là quá tải (oversubscribed) và phải được gắn nhãn như vậy trong kết quả, giống các benchmark còn lại.

### B5. Xuất CSV thay vì chỉ in ra màn hình (BẮT BUỘC)
Mỗi lần đo ghi một dòng CSV, có tiêu đề: `schema_ver,platform,strategy,threads,read_pct,key_range,total_ops,rep,warmup,elapsed_ms,ops_per_sec,final_size,valid`. Dòng khởi động (`warmup=1`) được ghi nhưng bị bỏ qua khi phân tích, như các CSV khác của nhóm. **Lý do:** mọi số trong báo cáo đều được tính từ file bởi `analyze.py` và `make_report_figures.py`, để có thể tái tạo và kiểm tra lại; số chép tay từ màn hình thì không. Ngoài ra khi gom kết quả từ ba máy thì cần cột `platform`.

### B6. Kiểm tra tính đúng của list ngay trong benchmark (BẮT BUỘC)
Sau mỗi lần đo (nằm ngoài đoạn bấm giờ) gọi `list.validateStructure(expected)` với `expected = số phần tử nạp sẵn + tổng hiệu số add/remove thành công của các luồng`, và ghi kết quả vào cột `valid`. Chỉ cần mỗi luồng đếm cục bộ rồi cộng sau `join`, như test 3 trong `main.cpp`. **Lý do:** một list nhanh nhưng sai sẽ được báo là nhanh. Nếu `valid = 0` thì kết quả bị loại và chương trình thoát với mã khác 0.

### B7. Đổi `high_resolution_clock` thành `steady_clock` (BẮT BUỘC, một dòng)
**Lý do:** trên libstdc++ `high_resolution_clock` là bí danh của `system_clock`, có thể bị chỉnh giờ hệ thống làm sai khoảng thời gian; `steady_clock` đơn điệu và là loại các benchmark khác của nhóm dùng.

### B8. Làm tròn số thao tác theo luồng (NÊN)
`ops_per_thread = total_ops / num_threads` bỏ phần dư khi số luồng không chia hết (6, 12 luồng), trong khi thông lượng vẫn tính bằng `total_ops`. Thông lượng bị phóng đại nhẹ. Tính `ops_per_thread * num_threads` (số thao tác thực sự thực hiện) hoặc chia đều phần dư. Ghi `total_ops` thực vào CSV.

### B9. Nhiều hơn một kịch bản (NÊN)
Đề bài yêu cầu đánh giá "trong một kịch bản sử dụng bạn chọn". Hiện chỉ có một tỉ lệ (80% đọc, 10% thêm, 10% xóa). Đề xuất ba tỉ lệ: đọc nhiều 80/10/10, cân bằng 50/25/25, ghi nhiều 10/45/45 (tham số `--read-pct`). Fine-grained và Optimistic khác nhau chính ở thao tác đọc (`contains` của Optimistic không giữ khóa suốt đường đi) nên kết luận phụ thuộc vào tỉ lệ. Giữ `key_range = 2000`; nếu muốn thêm một cỡ list khác, giảm `total_ops` cho khóa lớn để một ô không chạy quá vài giây. Nên liên hệ với kịch bản A* (tỉ lệ add/pop/pop-rỗng nhóm đã đo trong `listops.csv`): benchmark này là kịch bản "tổng hợp", A* là kịch bản "thật".

### B10. Ghim luồng (tùy chọn)
Các benchmark A* ghi cột `pinned` (ghim thành công hay không). Nếu có thời gian, thêm `--cpus 0,1,2,...` dùng `pthread_setaffinity_np` trong `#ifdef __linux__` (macOS không ghim được; ghi `pinned=0`). Nếu không làm, cứ để không ghim và ghi rõ trong báo cáo là không ghim.

### B11. Trả lời giúp (HỎI)
Commit "benchmark ex2" cũng đổi `Optimistic.h`: hàm `find` bị chép inline vào ba hàm `add`, `remove`, `contains`. Hành vi giống nhau nhưng mã bị lặp ba lần. Bạn làm vậy vì lý do hiệu năng (tránh một lần gọi hàm, đã đo chưa) hay chỉ vì tiện? Nếu có số đo thì ghi vào commit; nếu không thì nên giữ hàm `find` để dễ đọc và dễ giữ đúng.

---

## C. Tài liệu và báo cáo

1. `ex2/README.md`: cập nhật phần test (bốn test, cách chạy `fine | optimistic | both`, ý nghĩa của mã thoát, kiểm tra lỗi cố ý của A2) và cách dựng, chạy benchmark (các tùy chọn B4, định dạng CSV B5).
2. Văn bản cho báo cáo (tiếng Việt, theo giọng "sản phẩm cuối", không kể lịch sử sửa lỗi): mô tả kịch bản, bảng thông lượng theo số luồng và tỉ lệ đọc (trung vị và IQR), thảo luận vì sao Optimistic hơn hoặc kém Fine-grained ở từng tỉ lệ, và hạn chế (số luồng vượt quá nhân, không ghim, chạy trong WSL2 hoặc Docker nếu có). Số liệu chỉ lấy từ lượt chạy cuối của bản đã gắn tag.
3. Phía điều phối sẽ làm sau khi định dạng CSV chốt: stage `ex2bench` trong `tools/experiment.py` (đọc số luồng từ `platform_<id>.json`, ghi `results/<id>/ex2/ex2_bench.csv`), phần phân tích và hình trong `analyze.py` / `make_report_figures.py`, và dòng S2 trong `docs/COMPLIANCE.md`. Bạn chỉ cần giữ đúng tên cột ở B5, hoặc báo cho tôi nếu đổi.

## D. Thứ tự làm và cách gửi
1. A1 đến A4, B1, B7 trước (nhỏ, chặn freeze). Gửi một commit riêng để dễ xem.
2. B2, B3, B4, B5, B6 (benchmark dùng được cho ba máy).
3. A5, A6, B8, B9, C1, C2, rồi tùy chọn B10.
Mỗi bước: `make test` và `make test-tsan` xanh, chạy thử lỗi cố ý của A2, rồi mở yêu cầu hợp nhất vào `main`. Sau khi merge, **không sửa mã `ex2/` nữa** cho đến lượt chạy cuối; sau freeze, lượt chạy cuối chạy `ex2bench` trên cả ba máy từ cùng một tag, cùng với các stage khác.
