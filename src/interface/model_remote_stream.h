/**
 * @file model_remote_stream.h
 * @brief remote_stream 推流模块接口
 */

#pragma once

class IModelRemoteStream {
public:
    virtual ~IModelRemoteStream() = default;

    virtual void OnInit() = 0;
    virtual void Start() = 0;
    virtual void Stop() = 0;
};
