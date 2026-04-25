# DJI 电机统一单位与参数限制

## 1. 文档目的

本文档用于说明当前工程中 `DJI` 电机驱动统一后的物理量语义、默认减速比、控制边界以及默认 PID 限制参数的换算依据。

## 2. 统一后的单位语义

### 2.1 原始反馈

`DJI_Motor_Measure_s` 保留原始反馈字段：

- `last_ecd`
- `ecd`
- `speed_rpm`
- `real_current`
- `temperature`

### 2.2 标准反馈

驱动在原始解析完成后，统一生成：

- `fb.rot.pos_rad`
- `fb.rot.vel_radps`
- `fb.rot.cur_ma`
- `fb.rot.tor_nm`
- `fb.out.pos_rad`
- `fb.out.vel_radps`
- `fb.out.cur_ma`
- `fb.out.tor_nm`

其中：

- `rot` 为转子侧物理量
- `out` 为输出轴物理量
- 底盘与上层控制默认使用 `out`

## 3. 默认减速比

- `M3508`：`19.21`
- `M2006`：`36.0`
- `GM6020`：`1.0`

若初始化未显式配置 `phy_cfg.ratio`，则由 `DJI` 驱动内部默认参数逻辑补齐，而不是由通用单位模块补齐。

## 4. 默认电流与力矩换算

当前工程默认采用如下近似/标称换算：

这些默认参数现维护在 `DJImotor` 驱动内部，`unit_convert` 不再持有任何具体电机型号参数。

### 4.1 M3508

- CAN 控制原始电流范围：`-16384 ~ 16384`
- 对应扭矩电流范围：`-20A ~ 20A`
- 默认 `cur_ma_per_raw = 20000 / 16384 ≈ 1.2207 mA/raw`
- 连续最大输出扭矩：`3 N·m`
- 手册转矩常数：`0.3 N·m/A`
- 默认 `tor_nm_per_ma = 0.3 / 1000 = 0.0003 N·m/mA`
- 反馈温度字节：`DATA[6]`

### 4.2 M2006

- CAN 控制原始电流范围：`-10000 ~ 10000`
- 对应扭矩电流范围：`-10A ~ 10A`
- 默认 `cur_ma_per_raw = 1.0 mA/raw`
- 连续最大输出扭矩：`1 N·m`
- 手册转矩常数：`0.18 N·m/A`
- 默认 `tor_nm_per_ma = 0.18 / 1000 = 0.00018 N·m/mA`
- `C610` 官方反馈表未给出温度字节，当前统一反馈中 `tmp_c` 默认置 `0`

### 4.3 GM6020

- 默认按直驱处理，减速比 `1.0`
- 连续电流参考：`1.62A`
- 控制报文原始目标值范围：`-30000 ~ 30000`
- 反馈报文 `DATA[4:5]` 与控制报文保持同一“转矩电流 raw 域”，一个是目标值，一个是观测值
- 手册转矩常数：`741 mN·m/A = 0.741 N·m/A`
- 默认 `tor_nm_per_ma = 0.741 / 1000 = 0.000741 N·m/mA`
- 官方手册仅给出反馈字段名“实际转矩电流”，**未明确给出 raw->A 的映射关系**
- 当前默认 `cur_ma_per_raw = 0`，统一反馈层不再构造 `cur_ma`/`tor_nm` 的物理量近似值
- 原始观测值保留在 `measure.real_current`
- 默认 `tor_nm_per_ma = 0.000741 N·m/mA`
- 反馈温度字节：`DATA[7]`

> 说明：GM6020 电流环由电调内部完成，当前工程只在本地保留位置环与速度环；速度环输出直接生成目标转矩电流 raw，并按 `floor(30000 / 1.2) = 25000` 做安全限幅。

## 5. 官方规格参考

### 5.1 M3508

- 空载转速：`482 rpm`
- 连续最大扭矩：`3 N·m`
- `3 N·m` 下最大转速：`469 rpm`
- 环境温度：`0~50℃`
- C620 最大持续电流：`20A`

### 5.2 M2006

- 空载转速：`500 rpm`
- 连续最大扭矩：`1 N·m`
- `1 N·m` 下最大转速：`416 rpm`
- 环境温度：`0~55℃`
- C610 最大持续电流：`10A`

### 5.3 GM6020

- 空载转速：`320 rpm`
- 额定扭矩（最大持续扭矩）：`1.2 N·m`
- 额定扭矩下最大转速：`132 rpm`
- 额定电流（最大持续电流）：`1.62A`
- 环境温度：`0~55℃`

## 6. 默认 PID 限制参数换算依据

### 6.1 M3508 驱动轮

当前默认改为：

- 速度环输出单位：`mA`
- 速度环 `MaxOut`：由旧值 `16000 raw` 换算为 `16000 * 20000 / 16384 ≈ 19531 mA`
- 速度环 `DeadBand`：由旧转子侧 `60 deg/s` 换算到输出轴 `rad/s`
- 位置环输出单位：`rad/s`
- 位置环 `MaxOut`：由旧转子侧 `36000 deg/s` 按减速比折算到输出轴 `rad/s`
- 位置环 `DeadBand`：由旧转子侧 `2 deg` 折算到输出轴 `rad`

### 6.2 GM6020 舵向电机

当前默认改为：

- 电流环：由电调内部完成，本地默认不启用 `CURRENT_LOOP`
- 速度环输出单位：`目标转矩电流 raw`
- 速度环 `IntegralLimit`：`25000`
- 速度环 `MaxOut`：`25000`
- 速度环 `DeadBand`：由旧 `6 deg/s` 换算为 `rad/s`
- 位置环输出单位：`rad/s`
- 位置环 `MaxOut`：由旧 `1920 deg/s` 换算为 `rad/s`
- 位置环 `DeadBand`：由旧 `0.1 deg` 换算为 `rad`

## 7. 当前实现范围

当前工程已完成：

- `DJI` 原始反馈结构收敛
- `DJI` 统一反馈结构 `fb.rot / fb.out` 接入
- `DJI` 解码后立即换算到标准单位
- `DJI` 速度、电流、力矩的一阶滤波接入
- `DJI` 控制环反馈量切换到统一单位
- 底盘 `adapter/legacy ops` 已切换到 `fb.out`

## 8. 后续建议

- 对 GM6020 的电流换算常数做台架实测校核
- 对 M3508/M2006 的力矩常数做实测修正
- 将 `mcu_comm` 协议字段名与单位同步到新规范
- 将所有文档中旧的 `deg/s`、`total_angle` 语义逐步废弃

## 9. 参考资料

- RoboMaster M3508 Gear Motor: https://www.robomaster.com/en-US/products/components/detail/1278
- RoboMaster M2006 P36 Brushless DC Gear Motor: https://www.robomaster.com/en-US/products/components/detail/1277
- GM6020 云台电机: https://www.robomaster.com/zh-CN/products/components/general/gm6020
- RoboMaster C620 Brushless DC Motor Speed Controller User Guide: https://cdn-hz.robomaster.com/robomasters/public/document/RoboMaster%20C620%20Brushless%20DC%20Motor%20Speed%20Controller%20V1.0.pdf
- RoboMaster C610 无刷电机调速器使用说明: https://cdn-hz.robomaster.com/tem/RM%20C610%E6%97%A0%E5%88%B7%E7%94%B5%E6%9C%BA%E8%B0%83%E9%80%9F%E5%99%A8%E4%BD%BF%E7%94%A8%E8%AF%B4%E6%98%8E%20%E5%8F%91%E5%B8%83%E7%89%88.pdf
