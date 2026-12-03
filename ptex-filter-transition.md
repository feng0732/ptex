# Ptex 四边形子面（Subface）跨越过滤的连续性分析

分析对象：本仓库 Ptex 源码（`src/ptex/`，四边形 `mt_quad` 路径）。核心文件：

| 文件 | 职责 |
|---|---|
| `PtexSeparableFilter.cpp/.h` | 四边形可分离过滤器入口、跨边/跨角核分裂与派发 |
| `PtexSeparableKernel.h/.cpp` | 可分离核的数据结构、分裂/合并/旋转、主子面坐标变换、升降分辨率 |
| `PtexFilters.cpp` | box / bilinear / gaussian / bicubic 等具体核的构造 |
| `Ptexture.h` | `Res`、`FaceInfo`、`EdgeId`、`BorderMode`、`Options` 定义 |
| `PtexReader.cpp`、`PtexUtils.cpp` | 按 `Res` 取数据（mip 缩减）、2×2 box reduce |

---

## 1. 背景：Ptex 的子面拓扑与参数域

### 1.1 主面与四个子面

Ptex 中每个网格多边形（面，face）自带一张纹理，参数域统一为 `(u,v) ∈ [0,1]²`。当某个四边形需要比相邻面更细的分辨率时，Ptex 不做单面内部细分，而是用 **5 个 face 槽位** 表示它（`FaceInfo::flag_subface`，`Ptexture.h:274,285`）：

- 1 个**主面（main face）**：存放该四边形的粗分辨率数据，供相邻的粗面在跨边过滤时访问；
- 4 个**子面（subface）**：2×2 排列，各占主面参数域的一个象限，存放细分辨率数据，渲染该四边形内部时使用。

约定（由文件写入方通过邻接表保证，读取器不做校验，见 `PtexWriter.cpp:215` 只保留该标志位）：

```
主面参数域 (U,V) ∈ [0,1]²，四个象限与子面局部 (u,v)∈[0,1]² 的关系：

  V=1 ┌───────────┬───────────┐
      │ 子面3     │ 子面2     │   子面2: U=0.5+0.5u, V=0.5+0.5v   (e_top 侧)
      │ (0,1)     │ (1,1)     │
      ├───────────┼───────────┤
      │ 子面0     │ 子面1     │   子面0: U=0.5u,     V=0.5v       (e_bottom 侧)
      │ (0,0)     │ (1,0)     │   子面1: U=0.5+0.5u, V=0.5v
      └───────────┴───────────┘
  V=0
```

边编号（`Ptexture.h:94-98`，逆时针 CCW）：`e_bottom=0, e_right=1, e_top=2, e_left=3`。

一个粗面邻接一组子面时，`adjfaces[eid]` 存的是 **CCW 遍历时遇到的第一个（primary/主）子面**，另一个称为 secondary（从）子面（`Ptexture.h:229-230`）。两个子面之间通过各自的邻接表互相指向，形成 T 形接点（T-junction / "tee"）。

### 1.2 子面内部采样的参数缩放

过滤入口 `PtexSeparableFilter::eval()`（`PtexSeparableFilter.cpp:47-129`）对主面和子面走不同的建核分支：

- 主面（`:103-107`）：直接在自身分辨率 `f.res`、自身 `[0,1]²` 域上建核；
- 子面（`:93-102`）：**先把采样点和过滤宽度映射到"虚拟主面域"，按主面分辨率建核，再降一档分辨率**：

```cpp
// PtexSeparableFilter.cpp:95-101
uw = uw * width + blur * 2.0f;
vw = vw * width + blur * 2.0f;
buildKernel(k, u*.5f, v*.5f, uw*.5f, vw*.5f,
            Ptex::Res(f.res.ulog2+1, f.res.vlog2+1));   // 虚拟主面分辨率 = 子面分辨率 ×2
if (k.res.ulog2 == 0) k.upresU();
if (k.res.vlog2 == 0) k.upresV();
k.res.ulog2--; k.res.vlog2--;                            // 回到子面实际分辨率
```

即做变换 `U = u/2, V = v/2`（配合象限偏移，偏移在跨边变换时补上，见 §2），过滤宽度同样除以 2，建核分辨率取 `f.res+1`。这样：

- 子面在虚拟主面域中的 texel 网格，恰好与"若主面以子面同等密度存储"的网格完全重合（主面域每维 texel 数 = `2·f.res.u()`），位置天然对齐；
- 建核后若核分辨率为 0（1 texel，无法再降），先 `upresU/V()`（`PtexSeparableKernel.h:371-395`，每个权重一分为二、权重总和守恒）再降档，保证 `log2` 不会变成负数。

---

## 2. 子面与相邻整面之间的参数转换及过滤权重

跨边逻辑在 `PtexSeparableFilter::splitAndApply()`（`PtexSeparableFilter.cpp:132-209`）：核超出当前 face 边界时，用 `splitL/R/T/B`（`PtexSeparableKernel.h:148-232`）把核按边界**无重叠、无遗漏地切成若干片**，每片携带原权重的对应子集（只搬运 `ku/kv` 指针区间，不修改权重值），本地片留给本面，越界片经 `applyAcrossEdge()` 送到邻面。权重在分裂前后逐片求和守恒，最终统一除以核总权重 `_weight`（`:113,124`），这是跨面拼接不产生亮度跳变的归一化基础。

### 2.1 主面 → 子面：`adjustMainToSubface(eid)`

代码：`PtexSeparableKernel.h:266-300`，调用点 `PtexSeparableFilter.cpp:222-234`。

核此时在主面坐标系、主面分辨率下。变换分两步：

**第一步：分辨率降一档。** 若某维 `log2==0` 先 upres 保证非负，然后两维各 `log2--`，即 texel 索引空间整体缩小一半。

**第二步：按边做象限偏移，并判定目标是 primary 还是 secondary 子面。** 设降档后 `resu=res.u(), resv=res.v()`（即一个子面在自身域内的 texel 数）：

| 跨越的边 | primary 判定条件 | 坐标偏移（虚拟主面索引 → 子面局部索引） |
|---|---|---|
| `e_bottom`(0) | `u < resu`（左半=子面0） | `v -= resv`；非 primary 再 `u -= resu` |
| `e_right`(1) | `v < resv`（下半=子面1） | 非 primary 时 `v -= resv` |
| `e_top`(2) | `u >= resu`（右半=子面2） | primary 时 `u -= resu` |
| `e_left`(3) | `v >= resv`（上半=子面3） | `u -= resu`；primary 再 `v -= resv` |

本质就是把主面域 `[0,2·resu)×[0,2·resv)` 的索引，按命中的象限减去 `(resu,resv)` 的对应分量，落到子面局部 `[0,resu)×[0,resv)`。这与 §1.1 的 `U=0.5(+0.5u)` 映射严格互逆。

若落在 secondary 子面，`applyAcrossEdge` 还会沿邻接表前进到第二个子面（`:227-232`，`neid=(aeid+3)%4`），并修正旋转量 `rot`。随后核做 `rotate(rot)`（`:248`，由 `eid-aeid+2` 计算 CCW 旋转步数），并**递归调用 `splitAndApply`**（`:249`）——因为送进子面的片可能再次越过子面自己的边界（例如跨到另一个子面或 T 接点），需要二次分裂。

### 2.2 子面 → 主面：`adjustSubfaceToMain(eid)`

代码：`PtexSeparableKernel.h:302-311`，调用点 `PtexSeparableFilter.cpp:235-244`。

是 §2.1 的逆变换：先按边把局部索引加回主面象限偏移，再把两维分辨率各 `log2++`：

| 边 | 偏移 |
|---|---|
| `e_bottom` | `v += res.v()` |
| `e_right` | 无偏移 |
| `e_top` | `u += res.u()` |
| `e_left` | `u += res.u(); v += res.v()` |

注意偏移用的是**升档前**的 `res`（子面分辨率），而升档后主面网格正好是其 2 倍，所以加一个子面宽度 = 加半个主面宽度，与象限几何一致。

`applyAcrossEdge` 调用时传入的边号要按 primary/secondary 修正（`:242-243`，`k.adjustSubfaceToMain(eid - primary)`）；源码注释指出 secondary 子面的偏移恰好等价于"下一条边的 primary 偏移"，两种情形可以合并处理。

### 2.3 旋转与权重保持

- `rotate()`（`PtexSeparableKernel.h:254-264`）通过 `flipU/flipV + swapUV` 实现 0..3 次 90° 旋转，只翻转/交换权重数组顺序与 `u/v` 位置，**不改变任何权重数值**，核总权重 `Σku·Σkv` 不变。
- 分辨率档位改变时：
  - `downresU/V`（`:313-369`）把相邻 texel 权重**成对相加**（奇数头/尾样本单独保留或丢弃），权重总和守恒；
  - `upresU/V`（`:371-395`）把每个权重**劈成两半**，总和同样守恒。
- 因此，同一片核无论经过"主→子（降档+偏移）"还是"子→主（偏移+升档）"，其携带的权重总量与它在原面网格上覆盖的物理区域始终对应。最终 `eval()` 用固定的 `1/_weight` 归一化（`PtexSeparableFilter.cpp:124`），各分片按面积比例拼回完整核。

### 2.4 角点（T 接点）处理

核同时在两个方向越界时进入 `applyToCorner()`（`PtexSeparableFilter.cpp:254-325`），它绕角点 CCW 遍历汇集角点周围各面：

- 遇到"子面→主面"的 T 形接点（`:291-300`）：用 `adjustSubfaceToMain(eid + primary*2)` 做坐标/分辨率变换后递归 `splitAndApply`，保证从两个子面汇聚到同一主面角点时落在同一 texel 邻域；
- 普通 4 价角点（valence 4）：直接送对角面 `applyToCornerFace()`（`:328-342`），其中同样对主/子面异质边界调用 `adjustMainToSubface(eid+3)` 或 `adjustSubfaceToMain(eid+3)`；
- 5 价及以上：`makeSymmetric()`（`PtexSeparableKernel.h:397-455`）把核强制对称后**均摊**给每个角面，并补偿 `_weight`；
- 2/3 价：直接丢弃角片，仅从 `_weight` 中扣减对应权重。

---

## 3. 不同分辨率下连续性成立的条件

把"连续"拆成两个独立要求：**纹理位置连续**（同一世界点在两边映射到同一 texel 网格位置）和**过滤尺度连续**（同一物理足迹在两边得到形状/权重一致的核）。

### 3.1 位置连续性：由虚拟主面网格保证

子面建核时统一在 `f.res+1` 的虚拟主面分辨率、`(u/2,v/2)` 坐标下进行（§1.2）；跨边变换只是加减 `resu/resv` 的整数倍索引和整档升降分辨率（§2）。因此，只要满足：

1. **邻接表正确**：`adjfaces/adjedges` 如实描述 2×2 子面与相邻面的连接，primary 子面为 CCW 第一个（库本身不校验，错误拓扑会直接产生错位接缝）；
2. **子面分辨率按 2 的幂存储且四个子面同构**：`Res` 以 `log2` 存储（`Ptexture.h:159-176`），主/子面分辨率天然相差整 1 档，象限边界正好落在 texel 边界上，不产生半 texel 错位；

则同一物理位置从主面侧和子面侧计算，落在虚拟主面网格上的 texel 索引完全相同，**位置连续性恒成立**，与两边分辨率是否相同无关。

### 3.2 过滤尺度连续性：要求两边选中同一 mip 档位

建核分辨率由足迹宽度经 `calcResFromWidth(w)=127-exponent(w)`（`PtexUtils.h:111-119`，即 `ceil(log2(1/w))`）逐维独立决定。对同一物理足迹（占父四边形比例 p，主面侧传入 `W=p`、子面侧传入 `w=2p`）：

- 子面侧输入宽度减半、分辨率基准加 1（§1.2），两个效应正好抵消——**主面侧与子面侧在虚拟主面域中算出的核分辨率档位相同**：`calcResFromWidth(0.5·w)=calcResFromWidth(W)`。mip 选择阈值（`w=1/2^n` 处的跳变）在两边同步触发，不会出现"一边刚跳档、另一边没跳"的尺度错位。`width` 缩放项与 `blur` 附加项在父四边形单位下两侧也分别相等（blur 的 `*2` 补偿推导见 §4.2 第 3 点），阈值边界两侧一致。
- 当 `Options::lerp` 开启时，相邻 mip 档之间的混合系数 `lerp2=(uw-uwlo)/uwlo`（`PtexFilters.cpp:155`）也因宽度减半/基准加一而在两边一致，混合比例连续。
- 随后在 `apply()`（`PtexSeparableFilter.cpp:345-363`）中，核按目标 face 的实际分辨率逐维 `downres`：主面侧最多降到主面粗分辨率，子面侧可保留细分辨率。

所以**尺度连续的充分条件**是：跨 T 接点的两个面在该足迹下，核降档后实际作用的数据分辨率一致——具体地说，要么足迹足够宽（宽过滤/远距离），使核在主面侧也降到与主面存储分辨率相同的低档，两边都在粗 mip 上做 box 型加权；要么主面存放的粗数据本身就等于子面细数据的 2×2 盒式平均。`width` 与 `blur` 两个宽度参数本身在父四边形尺度上两侧相等（见 §4.2 第 3 点），不构成额外障碍。

### 3.3 权重连续性的附加条件

- `downres` 是相邻权重求和、`upres` 是等分，对**非负核**（box、bilinear、bspline、gaussian）完全可逆且总和守恒，分片拼接处权重函数连续；
- 盒式 `reduce`（`PtexUtils.cpp:283-296`，mip 生成）与核降档都是 2×2 平均，盒滤波在任意降档次序下结果等价，这是 box 过滤器跨分辨率接缝最不明显的原因；
- 归一化 `1/(_weight·OneValue(dt))` 对所有分片统一进行，分裂/丢弃角片时 `_weight` 同步增减（`PtexSeparableFilter.cpp:319,323`），保证无覆盖缺口或重复计数。

---

## 4. 依据实际实现判定：哪些跨面情形仍会产生接缝

### 4.1 子面组内部（子面↔子面，同分辨率）——不产生机制性接缝

同一四边形的四个子面分辨率相同，内部边两侧都是 subface，`applyAcrossEdge` 中 `fIsSubface==afIsSubface`，跳过一切主/子面调整（`PtexSeparableFilter.cpp:221`），只做旋转和分裂。网格在象限边界处共线对齐，过滤位置与尺度完全连续。**唯一的接缝来源是写入的数据本身在子面边界不连续**（作者责任），过滤器不引入误差。

### 4.2 主面↔子面 T 接点、窄足迹且分辨率失配——会产生接缝（主要情形）

这是 Ptex 自适应分辨率的固有接缝。代码层面可确认两个实际成因，另有一个常被误读但实际保证连续的机制：

1. **两边对不同 mip 的数据采样。** 窄足迹（近距离、高倍放大）下，子面侧核保持在细分辨率，主面侧只能作用于粗 `f.res` 数据（`apply()` 的 downres 循环，`PtexSeparableFilter.cpp:362-363`）。库**不保证**主面粗数据等于四个子面的 2×2 盒式平均——它们是文件中独立存储、各自独立生成 mip 金字塔的两份数据（`PtexReader.cpp:765-794` 按 face 独立缩减）。若作者写入时未保持这种层级一致，跨边两侧平均出的颜色即不同。
2. **核形状在降档后不再一致。** 对带负瓣的锐化核（bicubic/Catmull-Rom/Mitchell，`PtexFilters.cpp:252-287`），"细核 downres 后作用于细数据"与"粗核直接作用于粗数据"并不等价：成对求和改变了负瓣的相对位置，`makeSymmetric` 注释也明确提到负权重相消问题（`PtexSeparableKernel.h:427-453`）。即使粗数据是细数据的盒式平均，锐化核在 T 接点两侧的振铃/锐度量仍不同，表现为细侧更锐、粗侧更糊的可见分界。盒式/双线性等非负核此效应显著较弱。
3. **`blur` 项经 `*2` 补偿后在物理尺度上连续（易误读点，非接缝源）。** 主面分支 `uw = uw*width + blur`（`:104`），而 1 个主面局部单位 = 1 个父四边形单位，故 blur 在父四边形单位中贡献 `blur`；子面分支为 `uw = uw*width + blur*2.0f` 后整体再 `*0.5f`（`:95-97`），blur 项变成 `0.5·2·blur = blur`，**在父四边形单位中与主面侧完全相等**。对同一物理足迹（设占父四边形比例 p），调用方在主面传入 `W=p`、在子面传入 `w=2p`，于是宽度项 `0.5·w·width = p·width = W·width` 也相等。可见 `blur*2.0f` 恰恰是为抵消子面 `*0.5f` 缩放、保证跨 T 接点两项过滤宽度都落在统一父四边形尺度上而做的补偿，不应视为缺陷；若朴素地写 `+ blur` 再减半，反而会让子面侧 blur 的物理尺寸只有主面侧的一半。仅当调用方把 blur 误当作"子面局部域单位"理解时，其数值才会表现为 2 倍关系——实现本身是自洽的。

### 4.3 非常规价数角点——会产生接缝

- valence ≥ 5：核被 `makeSymmetric()` 强制对称并均摊（`PtexSeparableFilter.cpp:308-319`），原本各向异性的足迹被替换，角点处过滤方向和尺度被改变，和边内部的结果之间存在系统性偏差；负权重核还会触发 scale 钳制（`PtexSeparableKernel.h:435-453`），进一步限制锐化量。
- valence 2/3：角片被直接丢弃并扣减权重（`:321-324`），角点附近纹理被"挖空"一块贡献，依赖归一化补偿，在高频内容上可见。
- T 接点角点虽有专门的 tee 变换（§2.4），但它只解决**位置**映射；分辨率失配问题与 4.2 相同，仍然存在。

### 4.4 网格边界（无邻面，`adjface==-1`）——按 BorderMode 产生接缝

`splitAndApply` 在无邻面时把越界片 `mergeL/R/T/B` 回边界 texel（`PtexSeparableFilter.cpp:138-143,168,...`；合并实现 `PtexSeparableKernel.h:110-146`）：

- `m_clamp`（默认）：越界权重累加到边缘 texel，边界处形成拉伸/发灰的条带；
- `m_black`：越界权重不累加（`mode != m_black` 判断），但仍计入 `_weight` 归一化，边界变暗；
- `m_periodic`：环绕到本面对侧，仅在拓扑真正周期时无缝，否则同样错位。

### 4.5 `noedgeblend` 选项——所有面边/子面边都退化为接缝

`Options::noedgeblend=true` 时完全不分裂、不跨面，越界部分一律 merge（`PtexSeparableFilter.cpp:138-145`）。该选项仅供调试或按多边形独立渲染使用（`Ptexture.h:967`），开启后任何跨边过滤连续性都不存在。

### 4.6 点过滤与常量邻域——无核拼接问题，但也无连续性保证

- `f_point`（`PtexFilters.cpp:45-66`）只做最近邻钳制，不建核、不跨边，子面/主面边界两侧可能取到不同 texel，接缝完全取决于数据；
- `isNeighborhoodConstant()` 时直接返回常量（`PtexSeparableFilter.cpp:62-66`），整个邻域同值，天然无缝——`PtexWriter::flagConstantNeighorhoods()`（`PtexWriter.cpp:939-1019`）在标注该标志时会绕 T 接点完整遍历一圈确认常量一致性。

### 4.7 超宽核的 res-0 分支——接缝被弱化但不消除

当单轴过滤宽度 `uw ≥ 1`（`PtexFilters.cpp:197-208`）时退化为每面 2 个权重的 Hermite 平滑、res=0；此时主/子面都只在面常量级混合，分辨率失配被压缩到最小，但主面与子面的常量值若不同，T 接点上仍有分界。

---

## 5. 结论汇总

1. **参数转换**：子面 = 主面参数域的一个象限，过滤器在子面内以 `(u/2,v/2)`、分辨率 `f.res+1` 的"虚拟主面网格"建核；跨 T 接点时 `adjustMainToSubface`（降档+象限偏移，含 primary/secondary 判定）与 `adjustSubfaceToMain`（逆偏移+升档）互为逆变换，配合 CCW 旋转 `rot=eid-aeid+2` 把核片送入邻面正确位置（`PtexSeparableKernel.h:266-311`，`PtexSeparableFilter.cpp:212-251`）。
2. **权重机制**：核分裂只搬运权重子集，upres/downres 分别做等分与成对求和，旋转不改权重；所有分片按统一 `_weight` 归一化，权重在任意主/子面穿越路径上守恒。
3. **连续性条件**：位置连续性在邻接表正确、2 的幂同构子面前提下恒成立；尺度连续性还要求两边实际作用的 mip 档位相同（宽足迹，或主面粗数据恰为子面数据的 2×2 盒式平均），并使用非负核。`width`/`blur` 参数经子面分支的 `*0.5` 与 `blur*2` 补偿后在父四边形尺度上两侧相等，本身不破坏连续性。
4. **仍会接缝的情形**：窄足迹下主/子面分辨率失配的 T 接点（尤其负权重锐化核、主面数据非子面盒式平均时）、valence≠4 的角点（强制对称/丢弃角片）、网格边界（clamp/black/periodic 合并）、`noedgeblend` 模式，以及点采样。同组四子面之间的内部边在机制上无缝，接缝只能来自作者写入的数据本身。
