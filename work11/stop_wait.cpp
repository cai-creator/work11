#include "common.h"
#include "stop_wait.h"

// ========== 私有常量配置 ==========
const double SW_LOSS_RATE = 0.2;    // 丢包率20%
const int SW_TIMEOUT_MS = 1500;     // 超时重传时间1500ms
const int SW_MAX_PACKET = 10;       // 模拟发送10个数据包

// ========== 私有全局变量（仅本文件可见） ==========
static mutex sw_mtx;
static condition_variable sw_cv;
static atomic<bool> sw_running{ false };
static atomic<int> sw_current_seq{ 0 };
static atomic<bool> sw_ack_received{ false };
static atomic<int> sw_send_count{ 0 };
static atomic<int> sw_loss_count{ 0 };

// 随机数生成器
static mt19937 sw_rng(random_device{}());
static uniform_real_distribution<double> sw_dist(0.0, 1.0);

// ========== 私有线程函数 ==========
static void sw_sender() {
    while (sw_running && sw_current_seq < SW_MAX_PACKET) {
        unique_lock<mutex> lock(sw_mtx);
        sw_ack_received = false;
        int seq = sw_current_seq;
        sw_send_count++;
        cout << "[Sender] Sending packet, sequence: " << seq << ", send count: " << sw_send_count << endl;

        // 等待ACK，超时重传
        bool timeout = !sw_cv.wait_for(lock, chrono::milliseconds(SW_TIMEOUT_MS), []() {
            return sw_ack_received.load();
            });

        if (timeout) {
            cout << "[Sender] Sequence " << seq << " timeout, preparing to retransmit" << endl;
            sw_loss_count++;
        }
        else {
            cout << "[Sender] Sequence " << seq << " ACK received, sending next packet" << endl << endl;
            sw_current_seq++;
        }
    }
    sw_running = false;
    cout << "[Sender] All packets sent, thread exiting" << endl;
}

static void sw_receiver() {
    while (sw_running) {
        unique_lock<mutex> lock(sw_mtx);
        int seq = sw_current_seq;

        // 随机丢包
        if (sw_dist(sw_rng) < SW_LOSS_RATE) {
            cout << "[Receiver] Sequence " << seq << " packet lost, no ACK sent" << endl;
            lock.unlock();
            this_thread::sleep_for(chrono::milliseconds(200));
            continue;
        }

        // 正常接收，返回ACK
        cout << "[Receiver] Sequence " << seq << " packet received, sending ACK" << endl;
        sw_ack_received = true;
        sw_cv.notify_one();
        lock.unlock();
        this_thread::sleep_for(chrono::milliseconds(200));
    }
    cout << "[Receiver] Receiver thread exiting" << endl;
}

// ========== 对外主函数实现 ==========
void stop_and_wait_main() {
    cout << "===== Problem 13: Stop-and-Wait Protocol Simulation =====" << endl;
    cout << "Configuration:" << endl;
    cout << "- Packet loss rate: " << SW_LOSS_RATE * 100 << "%" << endl;
    cout << "- Timeout retransmission time: " << SW_TIMEOUT_MS << "ms" << endl;
    cout << "- Total packets to send: " << SW_MAX_PACKET << endl << endl;

    // 重置状态
    sw_running = true;
    sw_current_seq = 0;
    sw_ack_received = false;
    sw_send_count = 0;
    sw_loss_count = 0;

    // 启动线程
    thread sender_thread(sw_sender);
    thread receiver_thread(sw_receiver);

    // 等待线程结束
    sender_thread.join();
    receiver_thread.join();

    // 统计结果
    cout << endl << "===== Simulation Complete - Statistics =====" << endl;
    cout << "Total packets: " << SW_MAX_PACKET << endl;
    cout << "Total send attempts: " << sw_send_count << endl;
    cout << "Packet loss/timeout count: " << sw_loss_count << endl;
    cout << "Retransmission rate: " << fixed << setprecision(2) << (sw_loss_count * 100.0 / sw_send_count) << "%" << endl;
}