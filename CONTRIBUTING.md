# 参与 DEPET 共研

先读 [产品原则](CONSTITUTION.md) 和 [双机验收步骤](docs/START-HERE.md)。在 [Issues](https://github.com/lucas1968/depet/issues) 认领一个可单独验证的问题。建议从最新的 main 新建分支。

```sh
git switch -c feat/offline-reunion
npm test
npm start
```

用有意义的分支名代替示例名。浏览器自检在 [本机 /check](http://127.0.0.1:8000/check)，点击 Run checks 后保持前台。更改生命引擎时另跑 `npm run cycle`，保留对照和未达标结果。若新模型使历史回放拒绝构建，参照 [复现说明](docs/REPLAY.md)。

提交 PR 时请写明关联任务、复现步骤、观察结果和未测项。界面改动附录屏或截图。设备改动写清机型、系统版本、网络状态和失败次数。模拟结果和真机数据分开写。

存档包含完整的本地关系，排查问题请使用合成样本。提交前检查 `git diff --cached`，排除密钥、真实宠物存档、设备地址及私人日志。
