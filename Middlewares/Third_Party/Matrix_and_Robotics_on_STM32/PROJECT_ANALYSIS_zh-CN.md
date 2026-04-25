# Matrix_and_Robotics_on_STM32 各模块代码详细解读

## 0. 阅读说明

本文是面向新人学习者的“近似逐行”源码解读，覆盖项目自有模块：

- `src/utils.h/.cpp`
- `src/matrix.h/.cpp`
- `src/robotics.h/.cpp`
- `demo/Src/main.cpp`（仅和工具库相关部分）
- `demo/matlab/*.m`（用于结果对照）

不展开 `demo/Drivers/*` 里的 HAL/CMSIS 厂商代码。

### 0.1 项目运行逻辑总图

```text
math::limit/sign/loopLimit   (utils)
          |
          v
Matrixf + matrixf + vector3f (matrix)
          |
          v
姿态变换 + DH + Link + Serial_Link (robotics)
          |
          v
demo/main.cpp 构建机械臂参数并调用 fkine/jacob/ikine/rne
          |
          v
matlab脚本做参数和结果对照
```

### 0.2 你会看到的解读格式

每个函数按以下顺序讲：

1. 作用
2. 关键输入/输出
3. 近似逐行伪代码
4. 运行时注意点

---

## 1. 模块分工速览

### 1.1 `utils`：基础标量工具

- 提供限幅和符号函数，给 `robotics.cpp` 的三角函数边界处理和角度归一化使用。

### 1.2 `matrix`：固定维度矩阵模板

- `Matrixf<rows, cols>` 是核心数据容器。
- 通过 CMSIS-DSP 的 `arm_mat_*_f32` 实现矩阵加减乘、转置、缩放。
- `matrixf::inv` 自己实现 Gauss-Jordan 消元求逆。

### 1.3 `robotics`：机器人学算法层

- 姿态表示转换（RPY、四元数、角轴、齐次矩阵、twist）。
- `DH_t` 和 `Link` 负责单关节/单连杆建模。
- `Serial_Link<n>` 实现串联机构的 FK/Jacobian/IK/RNE。

### 1.4 `demo`：示例接线层

- 在 `main.cpp` 里给出 PUMA560/UR/SCARA 的建模与调用例程。
- MATLAB 脚本给出同参数对照，帮助验证数值行为。

---

## 2. `utils` 模块逐函数解读

源码：`src/utils.h`、`src/utils.cpp`

### 2.1 `math::limit(val, min, max)`

位置：`utils.cpp` 41-49 行

作用：把 `val` 限制到 `[min, max]`，但如果 `min > max`，直接返回原值。

伪代码：

```text
function limit(val, min, max):
    if min > max:
        return val
    else if val < min:
        val = min
    else if val > max:
        val = max
    return val
```

注意：

- 这里把“非法区间”当成“不限制”，是工程选择，不是数学标准定义。

### 2.2 `math::limitMin(val, min)` / `math::limitMax(val, max)`

位置：`utils.cpp` 51-61 行

作用：

- `limitMin`：只做下限保护。
- `limitMax`：只做上限保护。

伪代码：

```text
function limitMin(val, min):
    if val < min: val = min
    return val

function limitMax(val, max):
    if val > max: val = max
    return val
```

### 2.3 `math::loopLimit(val, min, max)`

位置：`utils.cpp` 63-74 行

作用：把值循环映射进 `[min, max]`，常用于角度环绕。

伪代码：

```text
function loopLimit(val, min, max):
    if min >= max:
        return val
    if val > max:
        while val > max:
            val -= (max - min)
    else if val < min:
        while val < min:
            val += (max - min)
    return val
```

注意：

- 循环步长是区间长度 `max-min`，不做浮点 epsilon 判定。

### 2.4 `math::sign(val)`

位置：`utils.cpp` 76-82 行

作用：返回 `1 / -1 / 0`。

伪代码：

```text
function sign(val):
    if val > 0: return 1
    else if val < 0: return -1
    return 0
```

---

## 3. `matrix` 模块逐段解读

源码：`src/matrix.h`、`src/matrix.cpp`

## 3.1 `Matrixf<_rows, _cols>` 类结构

### 3.1.1 成员

- `arm_matrix_instance_f32 arm_mat_`：CMSIS-DSP 矩阵描述结构体。
- `float data_[_rows * _cols]`：静态数组，真实数据存放区。
- `rows_`、`cols_`：保存模板参数的运行时副本。

这意味着矩阵维度在编译期固定，运行时没有堆分配。

### 3.1.2 构造和拷贝

位置：`matrix.h` 22-32 行

近似流程：

```text
default ctor:
    arm_mat_init_f32(&arm_mat_, rows, cols, data_)

ctor(data):
    call default ctor
    memcpy(input -> data_)

copy ctor(mat):
    call default ctor
    memcpy(mat.data_ -> data_)
```

注意：

- 先 init 再 memcpy，确保 `arm_mat_` 始终绑定本对象的 `data_`。

### 3.1.3 `operator[]`

位置：`matrix.h` 42 行

返回某一行起始地址，支持 `mat[i][j]` 访问。

伪代码：

```text
operator[](row):
    return &data_[row * cols]
```

注意：

- 不做越界检查。

## 3.2 四类运算符重载

### 3.2.1 赋值与复合运算

位置：`matrix.h` 45-68 行

- `=`：`memcpy`
- `+=`：`arm_mat_add_f32`
- `-=`：`arm_mat_sub_f32`
- `*=`、`/=`：`arm_mat_scale_f32`

### 3.2.2 返回新矩阵的算术运算

位置：`matrix.h` 69-99 行

- `+`、`-`、`*标量`、`/标量`
- 全部创建临时 `res`，再调 `arm_mat_*` 写入 `res`。

### 3.2.3 友元：`标量 * 矩阵`

位置：`matrix.h` 87-93 行

内部仍是 scale，语法糖用途。

### 3.2.4 矩阵乘法

位置：`matrix.h` 100-108 行

伪代码：

```text
operator*(mat1, mat2):
    res = Matrixf<rows, cols2>()
    arm_mat_mult_f32(mat1, mat2, res)
    return res
```

## 3.3 子块与结构操作

### 3.3.1 `block<rows, cols>(start_row, start_col)`

位置：`matrix.h` 111-120 行

逻辑：逐行 `memcpy` 复制目标子块。

伪代码：

```text
res = zero matrix (rows x cols)
for row in [start_row, start_row + rows):
    copy cols elements from source row segment to res row
return res
```

### 3.3.2 `row()` / `col()`

位置：`matrix.h` 122-124 行

- `row(r)` 实际是 `block<1, cols>(r, 0)`
- `col(c)` 实际是 `block<rows, 1>(0, c)`

### 3.3.3 `trans()` / `trace()` / `norm()`

位置：`matrix.h` 127-141 行

- `trans`：调 CMSIS `arm_mat_trans_f32`
- `trace`：求主对角线和
- `norm`：`sqrt((A^T * A)[0][0])`

注意：

- `norm` 实现更适合列向量；对一般矩阵不等价于标准 Frobenius 范数。

## 3.4 `matrixf` 命名空间函数

### 3.4.1 `zeros / ones / eye / diag`

位置：`matrix.h` 159-190 行

这组函数都是“创建局部数组 -> 填值 -> 构造 `Matrixf` 返回”。

### 3.4.2 `inv`（求逆核心）

位置：`matrix.h` 193-245 行

这是本库最关键的手写算法之一，使用 Gauss-Jordan 消元法。

近似逐行伪代码：

```text
function inv(A):
    create ext = [A | I]  // 维度 n x 2n

    for i in 0..n-1:
        // 1) 选主元：找第 i 列绝对值最大的行
        abs_max = abs(ext[i][i])
        abs_max_row = i
        for row in i..n-1:
            if abs(ext[row][i]) > abs_max:
                update abs_max, abs_max_row

        // 2) 判断奇异
        if abs_max < 1e-12:
            return zero matrix

        // 3) 行交换（把主元换到第 i 行）
        if abs_max_row != i:
            swap ext[i] and ext[abs_max_row]

        // 4) 第 i 行归一化（主元变 1）
        k = 1 / ext[i][i]
        for col in i..2n-1:
            ext[i][col] *= k

        // 5) 消掉其它行第 i 列
        for row in 0..n-1:
            if row == i: continue
            k = ext[row][i]
            for col in i..2n-1:
                ext[row][col] -= k * ext[i][col]

    // 6) 取右半块作为结果
    result = ext[:, n:2n]
    return result
```

注意：

- 奇异时返回零矩阵，不返回显式错误码。

## 3.5 `vector3f::hat` 与 `vector3f::cross`

位置：`matrix.cpp` 274-283 行

### 3.5.1 `hat(vec)`

把 3x1 向量变为反对称矩阵：

```text
hat([x, y, z]) =
[ 0  -z   y
  z   0  -x
 -y   x   0 ]
```

### 3.5.2 `cross(vec1, vec2)`

实现方式不是手写公式，而是：

```text
cross(a, b) = hat(a) * b
```

---

## 4. `robotics` 模块逐段解读

源码：`src/robotics.h`、`src/robotics.cpp`

## 4.1 姿态/位姿转换函数族

### 4.1.1 `r2rpy` 与 `rpy2r`

位置：`robotics.cpp` 19-43 行

#### `r2rpy(R)` 伪代码

```text
yaw   = atan2(R21, R11)
pitch = atan2(-R31, sqrt(R32^2 + R33^2))
roll  = atan2(R32, R33)
return [yaw, pitch, roll]
```

#### `rpy2r(rpy)` 伪代码

```text
compute c1,c2,c3 = cos(yaw,pitch,roll)
compute s1,s2,s3 = sin(yaw,pitch,roll)
fill 3x3 matrix by固定展开公式
return R
```

### 4.1.2 `r2angvec` 与 `angvec2r`

位置：`robotics.cpp` 45-73 行

#### `r2angvec` 伪代码

```text
theta = acos( clamp(0.5 * (trace(R)-1), -1, 1) )
if theta == 0 or theta == PI:
    use diagonal-based公式算旋转轴
else:
    use (R32-R23)/(2sin(theta)) 等公式算旋转轴
return [rx, ry, rz, theta]
```

#### `angvec2r` 伪代码

```text
r = angvec[0:3]
theta = angvec[3]
R = I + hat(r)*sin(theta) + hat(r)^2*(1-cos(theta))
return R
```

### 4.1.3 `r2quat / quat2r / quat2rpy / rpy2quat / quat2angvec / angvec2quat`

位置：`robotics.cpp` 75-157 行

这些函数遵循常见四元数和旋转矩阵互转公式，整体逻辑是：

1. 从输入求原始四元数分量或角轴参数。
2. 通过 `math::limit` 限制三角函数输入。
3. 用 `norm()` 把四元数归一化后返回。

对新人建议：

- 优先把四元数理解为“避免欧拉角万向锁的姿态容器”。
- 该库内部仍大量用旋转矩阵参与乘法和拼接。

### 4.1.4 齐次矩阵函数群

位置：`robotics.cpp` 159-220 行

- `t2r`：取 `T(0:2,0:2)`
- `r2t`：把 `R` 放到 4x4 左上角
- `t2p`：取 `T(0:2,3)`
- `p2t`：用单位旋转 + 平移构造 `T`
- `rp2t`：旋转和平移一起拼 `T`
- `invT`：用 `R^T` 和 `-R^T p` 计算逆变换

这是后续 FK/IK/RNE 的公共基础。

### 4.1.5 `t2twist` 与 `twist2t`

位置：`robotics.cpp` 222-240 行

#### `t2twist` 伪代码

```text
p = t2p(T)
angvec = t2angvec(T)
phi = angvec.axis * angvec.theta
return [p; phi]
```

#### `twist2t` 伪代码

```text
p = twist[0:3]
theta = norm(twist[3:6])
if theta == 0:
    axis = [0,0,0]
else:
    axis = twist[3:6] / theta
R = angvec2r([axis, theta])
return rp2t(R, p)
```

---

## 4.2 建模基元：`Joint_Type_e`、`DH_t`、`Link`

### 4.2.1 `Joint_Type_e`

定义在 `robotics.h` 76-80 行：

- `R`：转动关节
- `P`：移动关节

### 4.2.2 `DH_t::fkine`

位置：`robotics.cpp` 242-272 行

功能：按标准 DH 参数生成 `T_i^{i-1}`。

近似逐行伪代码：

```text
ct = cos(theta), st = sin(theta)
ca = cos(alpha), sa = sin(alpha)

T[0,0] = ct
T[0,1] = -st*ca
T[0,2] =  st*sa
T[0,3] =  a*ct

T[1,0] = st
T[1,1] = ct*ca
T[1,2] = -ct*sa
T[1,3] = a*st

T[2,0] = 0
T[2,1] = sa
T[2,2] = ca
T[2,3] = d

T[3,:] = [0,0,0,1]
return T
```

### 4.2.3 `Link` 构造与赋值

位置：`robotics.cpp` 274-325 行

逻辑都是“把传入参数复制到成员变量”，无额外计算。

### 4.2.4 `Link::T(q)`（核心）

位置：`robotics.cpp` 327-340 行

近似逐行伪代码：

```text
if joint type is R:
    if qmin >= qmax: theta = q + offset
    else:            theta = limit(q + offset, qmin, qmax)
else: // P
    if qmin >= qmax: d = q + offset
    else:            d = limit(q + offset, qmin, qmax)

return dh_.fkine()
```

关键点：

- R 关节改 `theta`，P 关节改 `d`。
- “`qmin >= qmax` 视为不限位”是该库约定。

---

## 4.3 `Serial_Link<n>` 逐函数解读

`Serial_Link` 定义在 `robotics.h`（模板实现都在头文件中）。

### 4.3.1 构造函数

位置：`robotics.h` 132-143 行

逻辑：

- 复制外部 `Link` 数组到内部 `links_`。
- 默认重力 `gravity_ = [0,0,-9.81]`，或使用调用者传入值。

### 4.3.2 `fkine(q)`：末端正运动学

位置：`robotics.h` 148-153 行

伪代码：

```text
T = I4
for i in 0..n-1:
    T = T * links_[i].T(q[i])
return T
```

### 4.3.3 `fkine(q, k)`：到第 k 节

位置：`robotics.h` 159-166 行

逻辑：

- 若 `k > n` 则截断为 `n`。
- 连乘前 `k` 个关节变换。

### 4.3.4 `T(q, kminus1)`：单节变换访问器

位置：`robotics.h` 172-176 行

逻辑：

- 若索引越界则钳制到 `n-1`。
- 返回 `links_[kminus1].T(q[kminus1])`。

### 4.3.5 `jacob(q)`：几何雅可比

位置：`robotics.h` 181-212 行

核心思想：

- 先算末端位置 `p_e`。
- 从基坐标开始逐关节前推，提取 `z_{i-1}` 和 `p_{i-1}`。
- R/P 关节分别套不同雅可比列公式。

近似逐行伪代码：

```text
p_e = t2p( fkine(q) )
T_prev = I4

for i in 0..n-1:
    z = T_prev(0:2,2)

    if joint i is R:
        p_prev = t2p(T_prev)
        T_prev = T_prev * LinkT(i, q[i])
        Jp = cross(z, p_e - p_prev)
        Jo = z
    else: // P
        T_prev = T_prev * LinkT(i, q[i])
        Jp = z
        Jo = [0,0,0]

    J(:,i) = [Jp; Jo]

return J
```

### 4.3.6 `ikine(Td, q0, tol, max_iter)`：数值逆解

位置：`robotics.h` 221-280 行

算法框架：牛顿法 + 步长衰减 + 简单阻尼补偿。

近似逐行伪代码：

```text
q = q0
step = 1

for iter in 0..max_iter-1:
    T = fkine(q)
    pe = t2p(Td) - t2p(T)
    we = t2twist(Td * invT(T))[3:5]
    err = [pe; we]

    if norm(err) < tol:
        return q

    J = jacob(q)

    for j in 0..4:
        dq = inv(J'J) * J' * err * step

        if dq[0] == INFINITY:
            dq = inv(J'J + 0.1I) * J' * err * step
            q = q + dq
            for each revolute joint:
                q[i] = loopLimit(q[i], -PI, PI)
            break

        T_new = fkine(q + dq)
        new_err = [t2p(Td)-t2p(T_new); t2twist(Td*invT(T_new))[3:5]]

        if norm(new_err) < norm(err):
            q = q + dq
            for each revolute joint:
                q[i] = loopLimit(q[i], -PI, PI)
            break
        else:
            step = step / 2

    if step < 1e-3:
        return q

return q
```

新人理解重点：

- 误差由“位置误差 + 姿态误差”拼成 6x1 向量。
- 更新量用 `J` 的正规方程近似（`J'J` 逆）。
- 步长衰减是防止一次走太大导致误差反而增大。

### 4.3.7 `rne(q, qv, qa, he)`：逆动力学（Newton-Euler）

位置：`robotics.h` 290-396 行

#### 阶段 A：前向递推（运动学状态）

记录每一节：

- 角速度 `w`
- 角加速度 `b`
- 关节点位置 `p`
- 关节点速度 `v`
- 关节点加速度 `a`
- 质心加速度 `ac`

伪代码（简化）：

```text
init all states to zero
T_0i = I4
T_prev = I4
ez = [0,0,1]

for i in 1..n:
    T_0i = T_0i * T(q, i-1)
    R_0i = t2r(T_0i)
    R_prev = t2r(T_prev)

    w_i  = w_{i-1} + qv_i * R_prev * ez
    b_i  = b_{i-1} + cross(w_{i-1}, qv_i*R_prev*ez) + qa_i * R_prev * ez
    p_i  = t2p(T_0i)
    v_i  = v_{i-1} + cross(w_i, p_i - p_{i-1})
    a_i  = a_{i-1} + cross(b_i, p_i-p_{i-1}) + cross(w_i, cross(w_i, p_i-p_{i-1}))
    ac_i = a_i + cross(b_i, R_0i*rc_i) + cross(w_i, cross(w_i, R_0i*rc_i))

    store w_i,b_i,p_i,v_i,a_i,ac_i
    T_prev = T_0i
```

#### 阶段 B：后向递推（力和力矩）

从末端往基座回推：

伪代码（简化）：

```text
initialize end-effector load f_n, mu_n from he

for i in n..1:
    T_i = T(q, i-1)
    P_i = t2p(T_i)
    R_iT = t2r(T_i)'
    R_prev = R_current * R_iT

    I_i_world = R_current * I_i * R_current'
    f_prev = f_i + m_i * ac_i - m_i * gravity
    mu_prev = mu_i
             + cross(f_i, R_current * rc_i)
             - cross(f_prev, R_current*(R_iT*P_i + rc_i))
             + I_i_world * b_i
             + cross(w_i, I_i_world * w_i)

    tau_i = mu_prev' * (R_prev * ez)

    store f_prev, mu_prev
    R_current = R_prev

return tau
```

读代码时要点：

- 这里大量中间量都在世界坐标系（0坐标）下表达。
- 末端外载 `he` 被拆成力和力矩灌入回推链。

---

## 5. `demo/Src/main.cpp` 解读（仅工具库相关）

## 5.1 主流程

1. 初始化 HAL、时钟、GPIO、TIM、USART。
2. 进入 `while(1)` 后持续运行机器人学示例计算。

### 5.2 PUMA560 示例（默认启用）

位置：`main.cpp` 109-139 行

代码意图：

1. 定义质量 `m`、质心矩阵 `rc`、惯量 `I`。
2. 按 DH 参数构造 6 个 `Link`。
3. 组装 `Serial_Link<6> p560`。
4. 给关节状态 `q/qv/qa` 与末端外载 `he`。
5. 调用：
   - `fkine`（正运动学）
   - `jacob`（雅可比）
   - `ikine`（逆运动学）
   - `rne`（逆动力学）

近似伪代码：

```text
define m, rc, I
links[0..5] = Link(...)
p560 = Serial_Link<6>(links)

q, qv, qa, he = test values
T     = p560.fkine(q)
J     = p560.jacob(q)
q_sol = p560.ikine(T, q_init)
tau   = p560.rne(q, qv, qa, he)
```

### 5.3 UR 和 SCARA 示例（注释块）

位置：`main.cpp` 141-173 行

用途：

- 给出另外两种机构的参数配置方式。
- SCARA 示例含 P 关节，方便验证混合关节逻辑。

### 5.4 示例层注意点

- `while(1)` 里每次都重新构建模型对象，教学演示可行，但实际工程应把常量模型放到循环外。
- `QR/SVD` 相关注释说明作者曾计划做更稳健求解器，但当前版本未完成。

---

## 6. MATLAB 脚本和 C++ 示例的对应关系

脚本：

- `demo/matlab/puma560.m`
- `demo/matlab/ur.m`
- `demo/matlab/scara.m`

## 6.1 PUMA560 对照

- MATLAB 中的 `m`、`I`、`r_i_ci` 与 `main.cpp` 中 `m/rc/I` 一致。
- MATLAB 调用 `fkine/jacob0/ikine/rne`，C++ 调用 `fkine/jacob/ikine/rne`，用于互相校验结果趋势。

## 6.2 UR 与 SCARA 对照

- 参数结构和偏置写法在两个环境保持同构。
- SCARA 在 MATLAB 中用 `mask` 限制 IK，C++ 版本暂无同等掩码接口。

结论：

- 这些脚本的主要价值是“同参数双实现对照”，便于排查模型参数错误和符号约定错误。

---

## 7. 给新人的阅读/调试顺序建议

建议按以下顺序读代码：

1. 先读 `utils`（理解 `limit/loopLimit` 的语义）。
2. 再读 `matrix`（弄清 `Matrixf` 内存模型和运算符）。
3. 再读 `robotics.cpp` 的姿态函数（感受表示转换）。
4. 再读 `DH_t`、`Link::T`（理解单节建模）。
5. 最后读 `Serial_Link::jacob -> ikine -> rne`（完整算法链）。
6. 用 `main.cpp` 的 PUMA560 示例对照 MATLAB 输出，做第一轮验证。

---

## 8. 简版问题点与改进建议

### 8.1 关键问题点

1. `ikine` 使用 `inv(J'J)`，奇异附近数值敏感。
2. `ikine` 以 `dq[0] == INFINITY` 判断问题，条件较粗糙。
3. `matrixf::inv` 失败时返回零矩阵，调用者拿不到失败标志。
4. 多处使用 `theta == 0/PI` 的浮点直接比较。
5. `src` 和 `demo/toolbox` 双份源码，存在维护漂移风险。

### 8.2 优先改进方向

1. 给 `inv`、`ikine` 增加显式状态返回（成功/失败/迭代次数）。
2. 将 IK 线性求解升级为阻尼最小二乘或 SVD/QR 路线。
3. 浮点边界改为 epsilon 判定。
4. 合并双份源码，保留单一真源。

---

## 9. 总结

这个项目的代码结构非常适合教学与原型验证：

- `utils` 保证数值输入边界；
- `matrix` 提供 MCU 可用的固定维度矩阵工具；
- `robotics` 把建模、运动学、动力学串成完整链路；
- `demo + matlab` 给出可复现实验入口。

如果你是第一次读机器人学代码，建议先把 `DH_t::fkine`、`Serial_Link::jacob`、`Serial_Link::ikine` 三个函数彻底读通，再去看 `rne`，学习曲线会平滑很多。

