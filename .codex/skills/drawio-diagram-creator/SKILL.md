---
name: drawio-diagram-creator
description: 专业图表绘制技能，支持通过DrawIO MCP创建系统架构图、程序流程图、时序图等多种标准图表。触发场景：(1) 需要绘制系统架构图或流程图时 (2) 需要可视化代码逻辑或数据流时 (3) 需要创建技术文档图表时 (4) 用户提及"绘制图表"、"流程图"、"架构图"、"时序图"等关键词时。自动处理Mermaid特殊字符错误，并记录生成的图表URL。
---

# DrawIO 图表创建器

## 概述

通过DrawIO MCP工具创建专业级图表，支持Mermaid语法，自动预防常见语法错误，并将生成的图表URL记录到本地文件。

## 支持的图表类型

### 1. 流程图 (flowchart)
用于展示程序逻辑、决策流程、系统架构。

**方向选项：**
- `TD` / `BT`：从上到下 / 从下到上
- `LR` / `RL`：从左到右 / 从右到左

**示例：**
```mermaid
flowchart TD
    A[开始] --> B{判断}
    B -->|是| C[执行]
    B -->|否| D[结束]
```

### 2. 时序图 (sequenceDiagram)
用于展示对象间的交互顺序。

**示例：**
```mermaid
sequenceDiagram
    participant A as 客户端
    participant B as 服务器
    A->>B: 请求
    B-->>A: 响应
```

### 3. 类图 (classDiagram)
用于展示类结构和关系。

### 4. 状态图 (stateDiagram)
用于展示状态转换。

## 错误预防机制

**重要：** 在生成Mermaid代码前，必须处理特殊字符。详见 [error-prevention.md](references/error-prevention.md)。

### 关键规则

1. **方括号 `[]`**：不能直接在节点文本中使用
   - 错误：`A[array[0]]`
   - 正确：`A[array 0]` 或 `A["array[0]"]`

2. **圆括号 `()`**：用于定义圆角矩形节点
   - 避免在文本中裸露使用

3. **花括号 `{}`**：用于定义菱形节点
   - 避免在文本中裸露使用

### 预处理检查清单

生成代码前检查：
- [ ] 节点文本中无裸露的 `[]`、`{}`、`()`
- [ ] 数组索引使用空格替代：`array index`
- [ ] 复杂文本用引号包裹

## URL记录功能

每次成功生成图表后，将URL记录到项目根目录的 `drawio_diagrams.md` 文件。

**记录格式：**
```markdown
## 图表名称
- 创建时间: YYYY-MM-DD HH:MM:SS
- 图表类型: [flowchart/sequenceDiagram/etc]
- 链接: [查看图表](URL)
```

## 使用流程

1. **确定图表类型**：根据需求选择合适的图表类型
2. **编写Mermaid代码**：遵循错误预防规则
3. **调用DrawIO MCP**：使用 `mcp_drawio-mcp_open_drawio_mermaid` 工具
4. **记录URL**：将返回的URL追加到 `drawio_diagrams.md`

## 快速参考

### 节点形状
```
A[矩形]      - 标准矩形
B(圆角矩形)   - 圆角矩形
C{菱形}      - 决策点
D((圆形))    - 连接点
```

### 连接线类型
```
A --> B   - 实线箭头
A --- B   - 实线无箭头
A -.-> B  - 虚线箭头
A ==> B   - 粗线箭头
```

### 子图
```
subgraph 名称
    A --> B
end
```

## 资源

### references/
- [error-prevention.md](references/error-prevention.md) - Mermaid错误预防详细指南
