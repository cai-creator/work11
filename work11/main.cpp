#include "common.h"
#include "ntp_server.h"
#include "stop_wait.h"
#include "sliding_window.h"

// 主菜单
void menu() {
    cout << "========================================" << endl;
    cout << "   Computer Network Course Design Menu  " << endl;
    cout << "========================================" << endl;
    cout << "1. Problem 12: NTP Network Time Protocol Server" << endl;
    cout << "2. Problem 13: Stop-and-Wait Protocol Simulation" << endl;
    cout << "3. Problem 14: Sliding Window Mechanism Simulation" << endl;
    cout << "0. Exit Program" << endl;
    cout << "========================================" << endl;
}

int main() {
    init_console();
    int choice = -1;
    while (true) {
        system("cls");
        menu();
        cout << "Please enter your choice: ";
        cin >> choice;
        cin.ignore(); // 忽略换行符，避免后续getline出错

        switch (choice) {
        case 1:
            system("cls");
            ntp_server_main();
            break;
        case 2:
            system("cls");
            stop_and_wait_main();
            break;
        case 3:
            system("cls");
            sliding_window_main();
            break;
        case 0:
            cout << "Program exiting. Thank you!" << endl;
            return 0;
        default:
            cout << "Invalid input. Please try again!" << endl;
            break;
        }

        // 执行完功能后暂停，按任意键返回菜单
        cout << endl << "Press any key to return to main menu..." << endl;
        _getch();
    }
    return 0;
}