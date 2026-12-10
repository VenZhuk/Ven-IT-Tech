#pragma once
#include "model.h"
#include <memory>
#include <vector>
#include <string>

class Command {
public:
    virtual ~Command() = default;
    virtual void execute() = 0;
    virtual void undo() = 0;
    virtual std::string name() const = 0;
};

class MoveMazeCommand : public Command {
public:
    MoveMazeCommand(MazeModel& m, int dr, int dc, std::string label)
        : model_(m), dr_(dr), dc_(dc), label_(std::move(label)) {}

    void execute() override {
        prevPos_ = model_.playerPos();
        prevSteps_ = model_.steps();
        model_.movePlayer(dr_, dc_);
    }

    void undo() override {
        model_.setPlayerPos(prevPos_);
        model_.setSteps(prevSteps_);
    }

    std::string name() const override { return label_; }

private:
    MazeModel& model_;
    int dr_, dc_;
    std::string label_;
    Pos prevPos_{};
    int prevSteps_ = 0;
};

class CommandHistory {
public:
    void run(std::unique_ptr<Command> cmd) {
        cmd->execute();
        log_.push_back(cmd->name());
        done_.push_back(std::move(cmd));
        undone_.clear();
    }

    bool undo() {
        if (done_.empty()) return false;
        done_.back()->undo();
        log_.push_back("undo");
        undone_.push_back(std::move(done_.back()));
        done_.pop_back();
        return true;
    }

    bool redo() {
        if (undone_.empty()) return false;
        undone_.back()->execute();
        log_.push_back(undone_.back()->name());
        done_.push_back(std::move(undone_.back()));
        undone_.pop_back();
        return true;
    }

    void clear() {
        done_.clear();
        undone_.clear();
        log_.clear();
    }

    const std::vector<std::string>& actionLog() const noexcept { return log_; }

private:
    std::vector<std::unique_ptr<Command>> done_;
    std::vector<std::unique_ptr<Command>> undone_;
    std::vector<std::string> log_;
};
