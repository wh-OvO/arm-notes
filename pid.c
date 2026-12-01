d = (err - prev_err)/ dt        //微分算法
d_raw = -(meas - prev_meas )/dt //两者等价
err = target - meas             //误差
prev_err = target - prev_meas   //上次误差

err - prev_err = (target - meas) - (target - prev_meas)
= -meas + prev_meas
= -(meas - prev_meas)//等价
：：：meas 在变大 → D 输出为负
      meas 在变小 → D 输出为正
      meas 不变   → D 输出为 0//阻尼，负反馈

-----------------------------------------------------------
情况 A：位置往目标靠近（meas 从 90° 变到 92°）
prev_meas = 90°
meas = 92°

d_raw = -(92 - 90) / 0.005 = -2 / 0.005 = -400° / s
D项输出 = Kd * d_raw = 0.5 * (-400) = -200//刹车防过冲
---------------------------------------------------------- -
情况 B：位置远离目标（meas 从 90° 变到 88°）
prev_meas = 90°
meas = 88°

d_raw = -(88 - 90) / 0.005 = -(-2) / 0.005 = +400° / s

D项输出 = Kd * d_raw = 0.5 * 400 = +200//
----------------------------------------------------------
情况 C：传感器跳变，位置突然变大（meas 从 90° 跳到 100°）
prev_meas = 90°
meas = 100°

d_raw = -(100 - 90) / 0.005 = -10 / 0.005 = -2000° / s

D项输出 = 0.5 * (-2000) = -1000//回拽
----------------------------------------------------------
arm_pid.c:195 - 239，四段，描述d项

c


d_term = 0.0f;                              /* ← 默认值：kd=0 或 dt<=0 时 D 就是 0 */

if ((p->kd != 0.0f) && (p->dt_s > 0.0f))    /* ← 总闸：kd=0 整块不进 */
{
    if (p->started == 0u)                     /* ← 第一拍：只存不算 */
    {
        p->prev_meas = meas;
        d_raw = 0.0f;
        p->started = 1u;
    }
    else
    {
        d_raw = -(meas - p->prev_meas) / p->dt_s;   /* ← 正常拍：差分，注意负号 */

        if ((p->d_max > 0.0f) && (fabs_f(d_raw)/*浮点绝对值，滤掉越界不合理数*/ > p->d_max))
        {
            d_raw = 0.0f;                    /* ← 合理性闸：跨接缝那拍直接丢 */
            p->d_state = 0.0f;                    /*   连滤波器状态也清 */
        }
    }

    if (p->d_tau_s > 0.0f)                    /* ← 一阶低通 IIR ：全称：Infinite Impulse Response（无限脉冲响应）*/
    {
        float alpha p->dt_s / (p->d_tau_s + p->dt_s);/*alpha：0~1 之间的“混合比例系数”，决定了滤波器每一拍“相信新数据多少，保留旧数据多少*/ =
        p->d_state = p->d_state + (alpha * (d_raw - p->d_state));
    }
    else
    {
        p->d_state = d_raw;                     /* ← 不滤波 */
    }

    d_term = p->kd * p->d_state;
}

p->prev_meas = meas;                        /* ← 在 if **外面**，kd=0 也照更 */
/**
iir：无限脉冲响应，一种带“记忆”（反馈）的滤波器。它的当前输出不仅取决于当前输入，还取决于上一次的输出自己，用极少的计算量就能实现很强的滤波效果
    实现：p->d_state = p->d_state + (alpha * (d_raw - p->d_state));
    alpha：alpha = dt / (tau + dt)，这是一阶低通滤波器离散化后的标准形式。
    dt：采样周期（两拍之间的时间间隔）
    tau：滤波器的时间常数（你期望的“平滑程度”，越大越平滑、响应越慢）
    alpha ≈ 1（dt 远大于 tau）：几乎完全相信新数据，滤波效果弱，响应快。
    alpha ≈ 0（dt 远小于 tau）：几乎完全保留旧数据，滤波效果强，响应慢。
    fabs_f 负责挡掉异常尖峰，alpha 决定平滑的力度，IIR 是实现这种平滑的高效算法结构。三者配合，让 D 项既能抑制高频噪声，又不会占用太多 MCU 资源