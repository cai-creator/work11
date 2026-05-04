#include "common.h"
#include "ntp_server.h"

// Winsock库链接
#pragma comment(lib, "ws2_32.lib")

// ========== NTP协议私有常量 ==========
#define NTP_PORT            123
#define NTP_EPOCH_OFFSET    2208988800UL
#define NTP_VERSION         4
#define NTP_MODE_CLIENT     3
#define NTP_MODE_SERVER     4

// ========== NTP私有结构体 ==========
typedef struct {
    uint8_t  li_vn_mode;
    uint8_t  stratum;
    uint8_t  poll;
    int8_t   precision;
    uint32_t root_delay;
    uint32_t root_dispersion;
    uint8_t  reference_id[4];
    uint32_t ref_ts_sec;
    uint32_t ref_ts_frac;
    uint32_t orig_ts_sec;
    uint32_t orig_ts_frac;
    uint32_t rx_ts_sec;
    uint32_t rx_ts_frac;
    uint32_t tx_ts_sec;
    uint32_t tx_ts_frac;
} ntp_packet;

// ========== 私有函数声明 ==========
static bool parse_time_string(const char* time_str, time_t* out_utc_time);

// ========== 私有函数实现 ==========
static bool parse_time_string(const char* time_str, time_t* out_utc_time) {
    struct tm tm_time = { 0 };
    if (sscanf_s(time_str, "%d-%d-%d %d:%d:%d",
        &tm_time.tm_year, &tm_time.tm_mon, &tm_time.tm_mday,
        &tm_time.tm_hour, &tm_time.tm_min, &tm_time.tm_sec) != 6) {
        cout << "Invalid time format! Please use \"YYYY-MM-DD HH:MM:SS\"" << endl;
        return false;
    }

    tm_time.tm_year -= 1900;
    tm_time.tm_mon -= 1;
    time_t local_time = mktime(&tm_time);
    if (local_time == -1) {
        cout << "Time conversion failed! Please check if the input time is valid" << endl;
        return false;
    }

    TIME_ZONE_INFORMATION tzi;
    DWORD tz_result = GetTimeZoneInformation(&tzi);
    long bias_seconds = tzi.Bias * 60;
    *out_utc_time = local_time - bias_seconds;
    if (tz_result == TIME_ZONE_ID_DAYLIGHT) {
        *out_utc_time -= tzi.DaylightBias * 60;
    }
    return true;
}

//对外主函数实现
void ntp_server_main() {
    cout << "===== Problem 12: NTP Time Synchronization Server =====" << endl;
    cout << "Please enter target synchronization time (format: YYYY-MM-DD HH:MM:SS):" << endl;
    cout << "Example: 2019-05-01 10:41:00" << endl;
    string time_str;
    getline(cin, time_str);

    // 解析目标时间
    time_t target_utc_time = 0;
    if (!parse_time_string(time_str.c_str(), &target_utc_time)) {
        return;
    }
    uint32_t target_ntp_sec = (uint32_t)target_utc_time + NTP_EPOCH_OFFSET;
    cout << "Target time parsed successfully, NTP timestamp: " << target_ntp_sec << endl;

    // 初始化Winsock
    WSADATA wsa_data;
    int wsa_result = WSAStartup(MAKEWORD(2, 2), &wsa_data);
    if (wsa_result != 0) {
        cout << "Winsock initialization failed, error code: " << wsa_result << endl;
        return;
    }

    // 创建UDP Socket
    SOCKET server_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (server_socket == INVALID_SOCKET) {
        cout << "Socket creation failed, error code: " << WSAGetLastError() << endl;
        WSACleanup();
        return;
    }

    // 绑定端口
    struct sockaddr_in server_addr;
    ZeroMemory(&server_addr, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(NTP_PORT);

    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        cout << "Port binding failed, error code: " << WSAGetLastError() << endl;
        cout << "Common solutions:" << endl;
        cout << "1. Run the program as Administrator" << endl;
        cout << "2. Execute 'net stop w32time' to stop Windows Time service (occupies port 123)" << endl;
        closesocket(server_socket);
        WSACleanup();
        return;
    }

    cout << endl << "NTP server started, listening on port: 123" << endl;
    cout << "Windows synchronization setup steps:" << endl;
    cout << "Control Panel → Clock and Region → Date and Time → Internet Time → Change settings" << endl;
    cout << "Server: localhost, then click 'Update now'" << endl;
    cout << "Press 'q' to stop server and return to main menu" << endl << endl;

    // 设置socket非阻塞，实现按q退出
    u_long non_block = 1;
    ioctlsocket(server_socket, FIONBIO, &non_block);

    struct sockaddr_in client_addr;
    int client_addr_len = sizeof(client_addr);
    char recv_buffer[sizeof(ntp_packet)] = { 0 };

    while (true) {
        // 检测退出按键
        if (_kbhit() && _getch() == 'q') {
            cout << "Stopping server..." << endl;
            break;
        }

        // 接收客户端请求
        int recv_len = recvfrom(server_socket, recv_buffer, sizeof(recv_buffer), 0,
            (struct sockaddr*)&client_addr, &client_addr_len);
        if (recv_len < sizeof(ntp_packet)) {
            this_thread::sleep_for(chrono::milliseconds(100));
            continue;
        }

        // 校验客户端请求
        ntp_packet* client_pkt = (ntp_packet*)recv_buffer;
        uint8_t mode = client_pkt->li_vn_mode & 0x07;
        if (mode != NTP_MODE_CLIENT) {
            continue;
        }

        cout << "Received NTP request from: " << inet_ntoa(client_addr.sin_addr) << ":" << ntohs(client_addr.sin_port) << endl;

        // 构造响应报文
        ntp_packet resp_pkt;
        ZeroMemory(&resp_pkt, sizeof(resp_pkt));
        resp_pkt.li_vn_mode = (0 << 6) | (NTP_VERSION << 3) | NTP_MODE_SERVER;
        resp_pkt.stratum = 2;
        resp_pkt.poll = 10;
        resp_pkt.precision = -6;
        resp_pkt.root_delay = htonl(0x00010000);
        resp_pkt.root_dispersion = htonl(0x00010000);
        resp_pkt.reference_id[0] = 'L';
        resp_pkt.reference_id[1] = 'O';
        resp_pkt.reference_id[2] = 'C';
        resp_pkt.reference_id[3] = 'L';

        uint32_t ntp_sec = htonl(target_ntp_sec);
        uint32_t ntp_frac = htonl(0x80000000);

        // 核心时间戳填充
        resp_pkt.orig_ts_sec = client_pkt->tx_ts_sec;
        resp_pkt.orig_ts_frac = client_pkt->tx_ts_frac;
        resp_pkt.ref_ts_sec = ntp_sec;
        resp_pkt.ref_ts_frac = ntp_frac;
        resp_pkt.rx_ts_sec = ntp_sec;
        resp_pkt.rx_ts_frac = ntp_frac;
        resp_pkt.tx_ts_sec = ntp_sec;
        resp_pkt.tx_ts_frac = ntp_frac;

        // 发送响应
        int send_len = sendto(server_socket, (char*)&resp_pkt, sizeof(resp_pkt), 0,
            (struct sockaddr*)&client_addr, client_addr_len);
        if (send_len == SOCKET_ERROR) {
            cout << "Response sending failed, error code: " << WSAGetLastError() << endl;
        }
        else {
            cout << "NTP response sent, synchronization completed" << endl << endl;
        }
    }

    // 资源清理
    closesocket(server_socket);
    WSACleanup();
    cout << "Server stopped" << endl;
}