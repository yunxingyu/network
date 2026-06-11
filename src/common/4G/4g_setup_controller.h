#pragma once

/**
 * @file 4g_setup_controller.h
 * @brief 4G模块初始化控制器 - 用系统调用和API替换4g_setup.sh脚本
 *
 * 封装以下操作:
 *  - GPIO电源控制 (sysfs)
 *  - 网络接口启停 (ioctl)
 *  - APN自动配置 (AT指令)
 *  - DHCP客户端管理
 *
 * 原4g_setup.sh脚本操作顺序: power_up → wait_usb0 → ifconfig up → configure_apn → udhcpc
 */

#pragma once

#include <string>
#include <cstdint>

namespace LDSpace {

class FourGSetupController {
public:
    FourGSetupController();
    ~FourGSetupController();

    static FourGSetupController *Instance();

    /**
     * @brief 4G模块上电
     * @return true成功 false失败
     */
    bool PowerUp();

    /**
     * @brief 4G模块下电
     * @return true成功 false失败
     */
    bool PowerDown();

    /**
     * @brief 等待网络接口出现
     * @param ifname 接口名称, 如 "usb0"
     * @param timeout_sec 最大等待秒数
     * @return true接口存在 false超时
     */
    bool WaitForInterface(const std::string &ifname, int timeout_sec = 10);

    /**
     * @brief 启用网络接口 (等同于 ifconfig up)
     * @param ifname 接口名称
     * @return true成功 false失败
     */
    bool BringInterfaceUp(const std::string &ifname);

    /**
     * @brief 关闭网络接口 (等同于 ifconfig down)
     * @param ifname 接口名称
     * @return true成功 false失败
     */
    bool BringInterfaceDown(const std::string &ifname);

    /**
     * @brief 检查网络接口是否存在
     * @param ifname 接口名称
     * @return true存在 false不存在
     */
    bool IsInterfaceExists(const std::string &ifname);

    /**
     * @brief 配置APN (读取ICCID自动选择运营商)
     * @return true成功 false失败
     */
    bool ConfigureApn();

    /**
     * @brief 启动DHCP客户端
     * @param ifname 接口名称
     * @return true成功 false失败
     */
    bool StartDhcpClient(const std::string &ifname);

    /**
     * @brief 停止DHCP客户端
     * @return true成功 false失败
     */
    bool StopDhcpClient();

    /**
     * @brief 完整的4G模块启动流程
     * @param ifname 网络接口名称, 默认 "usb0"
     * @return true成功 false失败
     */
    bool Start4G(const std::string &ifname = "usb0");

    /**
     * @brief 完整的4G模块关闭流程
     * @param ifname 网络接口名称, 默认 "usb0"
     * @return true成功 false失败
     */
    bool Stop4G(const std::string &ifname = "usb0");

private:
    /**
     * @brief 导出GPIO引脚
     * @param gpio_num GPIO编号
     * @return true成功 false失败
     */
    bool ExportGpio(int gpio_num);

    /**
     * @brief 设置GPIO方向
     * @param gpio_num GPIO编号
     * @param direction "in" 或 "out"
     * @return true成功 false失败
     */    
    bool SetGpioDirection(int gpio_num, const std::string &direction);

    /**
     * @brief 设置GPIO值
     * @param gpio_num GPIO编号
     * @param value 0或1
     * @return true成功 false失败
     */    
    bool SetGpioValue(int gpio_num, int value);

    /**
     * @brief 检查GPIO是否已导出
     * @param gpio_num GPIO编号
     * @return true已导出 false未导出
     */    
    bool IsGpioExported(int gpio_num);

    /**
     * @brief 打开串口设备
     * @param device 设备路径
     * @return 文件描述符, -1表示失败
     */    
    int OpenSerial(const std::string &device);

    /**
     * @brief 查找可用的4G模块串口设备
     * @return 设备路径, 空字符串表示未找到
     */    
    std::string FindTtyDevice();

    /**
     * @brief 发送AT指令并读取响应
     * @param tty_dev 串口设备路径
     * @param at_cmd AT指令
     * @param response 响应内容
     * @param timeout_ms 超时时间(毫秒)
     * @return true成功 false失败
     */
    bool SendATCommand(const std::string &tty_dev, const std::string &at_cmd,
                       std::string &response, int timeout_ms = 2000);

    /**
     * @brief 读取QCCID (ICCID)
     * @param tty_dev 串口设备
     * @param iccid 输出ICCID
     * @return true成功 false失败
     */                       
    bool ReadQCCID(const std::string &tty_dev, std::string &iccid);

    /**
     * @brief 根据ICCID前缀获取APN名称
     * @param iccid SIM卡ICCID
     * @return APN名称, 空字符串表示无匹配
     */    
    std::string GetApnByIccid(const std::string &iccid);

    static FourGSetupController *instance_;

    static constexpr int s_4g_gpio_num_   = 115;    // 4G模块电源控制GPIO编号
};

}  // namespace LDSpace
