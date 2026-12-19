# 声音数据模块

**脚本入口：** `eve.Sound()`

读取声音数据、解码器和采样信息，供 Audio 创建 Source。

## 基本用法

```squirrel
local sound = eve.Sound();
local pcm = sound.newSoundDataEmpty(44100, 44100, 16, 1);
print("duration=" + pcm.getDuration() + "\n");
local src = eve.Audio().newSource(pcm);
```

## 对象关系与调用时机

`Decoder` 流式解码压缩数据；`SoundData` 保存 PCM；`Sound` 负责两者创建；`Audio` 才负责播放。短音效完整解码，长音乐优先流式策略（受当前绑定能力限制）。

## 目标导向指南

### 从解码器准备静态声音

文件内容先以 Data 读入，再传给 `newDecoder(data)`；短音效用 `newSoundDataFromDecoder(decoder)` 完整解码，随后交给 Audio。可用采样率、声道数和 bit depth 做资源诊断。

### 异步预加载音乐

原生游戏启用 `thread`、`sound` 和 `audio` 模块后，可在主菜单首次显示后提交请求。在后续帧查询状态，等到 `ready` 再取出 PCM。相同路径的并发请求共享一个任务，解码结果由资源缓存持有。

```squirrel
local sound = eve.Sound()
local path = "assets/music/theme.mp3"
local waiting = sound.requestSoundData(path)
local music = null
function updateMusic() {
    if (!waiting) return
    local state = sound.soundDataStatus(path)
    if (state == "pending") return
    waiting = false
    if (state == "ready") {
        music = eve.Audio().newSource(sound.newSoundDataFromFile(path))
        music.play()
    }
}
```

请求返回 `false` 表示未提交，例如浏览器平台、未启用线程池、路径不支持或提交失败。状态 `unavailable` 表示未请求、加载失败或缓存已清除。解码未完成时调用 `newSoundDataFromFile` 会等待，切歌时可先保持原音乐播放。整首解码会占用 PCM 内存，播放期间请保留缓存。

### 从文件直接加载声音

`newSoundDataFromFile(path)` 经统一资源缓存解码音频文件（同一路径重复加载共享一份 PCM，文件变化时原地刷新，见 `ResourceManager`），返回的 SoundData 由缓存持有，不要自行释放。

### 生成程序化声音

`newSoundDataEmpty(samples, rate, bitDepth, channels)` 创建 PCM 容器。当前脚本绑定若不提供逐样本写入，应由原生插件或 Demo 生成数据，再交给 `Audio.newSource()`。

## 常见问题

- 把 Decoder 直接当 Source：先转换为 SoundData 或用 Audio 对应工厂。
- 声道/位深参数不匹配：先读取 decoder 元数据。
- 对长音乐一次性解码造成内存高峰：评估时长和格式。

## 使用要点

- 模块对象和它创建的资源对象应保存在全局或实体状态中，不要在每帧重复创建。
- 带 `update(dt)` 的系统应在 `eve_update` 调用；绘制方法应在 `eve_render` 调用。

**源码：** [`src/modules/sound/`](../../../src/modules/sound/)
**相关测试：** 在 [`test/`](../../../test/) 中搜索 `sound`。
