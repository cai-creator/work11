#include "common.h"
#include "sliding_window.h"

// ========== 私有常量配置 ==========
const int SEND_WINDOW_SIZE = 4;    // 发送窗口大小
const int RECV_WINDOW_SIZE = 4;    // 接收窗口大小
const double GB_LOSS_RATE = 0.2;   // 丢包率20%
const int GB_TIMEOUT_MS = 2000;    // 超时重传时间
const int MAX_SEQ = 20;             // 最大包序号

// ========== 私有全局变量（仅本文件可见） ==========
static mutex gb_mtx;
static atomic<bool> gb_running{ false };

// 发送方状态
static int send_base = 0;
static int send_next = 0;
// 接收方状态
static int recv_base = 0;
static bool recv_ack[MAX_SEQ] = { false };

// 统计变量
static int total_acked = 0;
static int total_sent_unacked = 0;
static int total_unsent_allowed = 0;
static int total_unallowed = 0;
static int total_recv_acked = 0;
static int total_recv_allowed = 0;
static int total_recv_unallowed = 0;
static int rwnd = RECV_WINDOW_SIZE;
static int cwnd = SEND_WINDOW_SIZE;

// 随机数生成器
static mt19937 gb_rng(random_device{}());
static uniform_real_distribution<double> gb_dist(0.0, 1.0);

// ========== 私有函数声明 ==========
static void calc_window_status();
static void status_printer();
static void gb_sender();
static void gb_receiver();
static void key_listener();

// ========== 私有函数实现 ==========
static void calc_window_status() {
    lock_guard<mutex> lock(gb_mtx);
    // 发送方状态
    total_acked = send_base;
    total_sent_unacked = send_next - send_base;
    int send_window = min(cwnd, rwnd);
    total_unsent_allowed = max(0, send_base + send_window - send_next);
    total_unallowed = MAX_SEQ - (send_base + send_window);

    // 接收方状态
    total_recv_acked = recv_base;
    total_recv_allowed = RECV_WINDOW_SIZE;
    total_recv_unallowed = MAX_SEQ - (recv_base + RECV_WINDOW_SIZE);
}

static void status_printer() {
    while (gb_running) {
        calc_window_status();
        system("cls");
        cout << "===== Problem 14: Sliding Window Mechanism - Real-time Status =====" << endl;
        cout << "===== Sender Status =====" << endl;
        cout << "Sent and acknowledged: " << total_acked << endl;
        cout << "Sent but not acknowledged: " << total_sent_unacked << endl;
        cout << "Allowed to send but not yet sent: " << total_unsent_allowed << endl;
        cout << "Not allowed to send: " << total_unallowed << endl;
        cout << "Receive window (rwnd) size: " << rwnd << endl;
        cout << "Available window size: " << max(0, min(cwnd, rwnd) - total_sent_unacked) << endl << endl;

        cout << "===== Receiver Status =====" << endl;
        cout << "Acknowledged and delivered to host: " << total_recv_acked << endl;
        cout << "Allowed to receive: " << total_recv_allowed << endl;
        cout << "Not allowed to receive: " << total_recv_unallowed << endl << endl;

        cout << "Press 'q' to stop simulation and return to main menu" << endl;
        this_thread::sleep_for(chrono::seconds(1));
    }
}

static void gb_sender() {
    while (gb_running && send_base < MAX_SEQ) {
        unique_lock<mutex> lock(gb_mtx);
        int send_window = min(cwnd, rwnd);
        // 窗口未满，发送数据包
        if (send_next < send_base + send_window && send_next < MAX_SEQ) {
            int seq = send_next;
            cout << "[Sender] Sending packet, sequence: " << seq << endl;
            send_next++;
            lock.unlock();
            this_thread::sleep_for(chrono::milliseconds(300));
        }
        else {
            // 窗口满，等待ACK
            lock.unlock();
            this_thread::sleep_for(chrono::milliseconds(200));
        }

        // 超时重传（GBN：超时重传所有已发送未确认的包）
        lock.lock();
        if (send_next > send_base) {
            static auto last_send_time = chrono::steady_clock::now();
            auto now = chrono::steady_clock::now();
            if (chrono::duration_cast<chrono::milliseconds>(now - last_send_time).count() > GB_TIMEOUT_MS) {
                cout << "[Sender] Timeout, retransmitting packets from sequence " << send_base << " to " << send_next - 1 << endl;
                send_next = send_base;
                last_send_time = now;
            }
        }
        lock.unlock();
    }
    gb_running = false;
    cout << "[Sender] All packets sent, thread exiting" << endl;
}

static void gb_receiver() {
    while (gb_running) {
        unique_lock<mutex> lock(gb_mtx);
        // 模拟收到数据包
        int recv_seq = send_next - 1;
        if (recv_seq < 0) {
            lock.unlock();
            this_thread::sleep_for(chrono::milliseconds(200));
            continue;
        }

        // 随机丢包
        if (gb_dist(gb_rng) < GB_LOSS_RATE) {
            cout << "[Receiver] Sequence " << recv_seq << " packet lost" << endl;
            lock.unlock();
            this_thread::sleep_for(chrono::milliseconds(300));
            continue;
        }

        // 累计确认（GBN）
        if (recv_seq == recv_base) {
            cout << "[Receiver] Sequence " << recv_seq << " packet received, sending ACK" << endl;
            recv_base++;
            send_base = recv_base;
            rwnd = RECV_WINDOW_SIZE;
        }
        else if (recv_seq > recv_base && recv_seq < recv_base + RECV_WINDOW_SIZE) {
            cout << "[Receiver] Sequence " << recv_seq << " packet out of order, buffering" << endl;
            recv_ack[recv_seq] = true;
        }
        else {
            cout << "[Receiver] Sequence " << recv_seq << " outside receive window, discarding" << endl;
        }

        // 处理缓存的连续包
        while (recv_ack[recv_base]) {
            recv_ack[recv_base] = false;
            recv_base++;
            send_base = recv_base;
        }

        lock.unlock();
        this_thread::sleep_for(chrono::milliseconds(300));
    }
    cout << "[Receiver] Receiver thread exiting" << endl;
}

static void key_listener() {
    while (gb_running) {
        if (_kbhit() && _getch() == 'q') {
            gb_running = false;
            cout << "Stopping simulation..." << endl;
            break;
        }
        this_thread::sleep_for(chrono::milliseconds(100));
    }
}

// ========== 对外主函数实现 ==========
void sliding_window_main() {
    cout << "===== Problem 14: Sliding Window Mechanism Simulation =====" << endl;
    cout << "Configuration:" << endl;
    cout << "- Send window size: " << SEND_WINDOW_SIZE << endl;
    cout << "- Receive window size: " << RECV_WINDOW_SIZE << endl;
    cout << "- Packet loss rate: " << GB_LOSS_RATE * 100 << "%" << endl;
    cout << "- Timeout retransmission time: " << GB_TIMEOUT_MS << "ms" << endl;
    cout << "- Maximum sequence number: " << MAX_SEQ << endl;
    cout << "Starting simulation in 3 seconds, press 'q' to stop..." << endl;
    this_thread::sleep_for(chrono::seconds(3));

    // 重置状态
    gb_running = true;
    send_base = 0;
    send_next = 0;
    recv_base = 0;
    memset(recv_ack, 0, sizeof(recv_ack));
    rwnd = RECV_WINDOW_SIZE;

    // 启动线程
    thread printer_thread(status_printer);
    thread sender_thread(gb_sender);
    thread receiver_thread(gb_receiver);
    thread key_thread(key_listener);

    // 等待线程结束
    sender_thread.join();
    receiver_thread.join();
    key_thread.join();
    printer_thread.join();

    // 最终统计
    system("cls");
    cout << "===== Simulation Complete - Final Statistics =====" << endl;
    calc_window_status();
    cout << "===== Sender Final Status =====" << endl;
    cout << "Sent and acknowledged: " << total_acked << endl;
    cout << "Sent but not acknowledged: " << total_sent_unacked << endl;
    cout << "Receive window (rwnd) size: " << rwnd << endl;
    cout << "Available window size: " << max(0, min(cwnd, rwnd) - total_sent_unacked) << endl << endl;

    cout << "===== Receiver Final Status =====" << endl;
    cout << "Acknowledged and delivered to host: " << total_recv_acked << endl;
    cout << "Allowed to receive: " << total_recv_allowed << endl;
}