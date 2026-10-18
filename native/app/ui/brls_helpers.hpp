#pragma once

#include <borealis/views/button.hpp>
#include <borealis/views/header.hpp>
#include <borealis/views/label.hpp>
#include <string>

inline brls::Button* makeButton(const std::string& text) {
    auto* b = new brls::Button();
    b->setText(text);
    return b;
}

inline brls::Label* makeLabel(const std::string& text) {
    auto* l = new brls::Label();
    l->setText(text);
    return l;
}

inline brls::Header* makeHeader(const std::string& text) {
    auto* h = new brls::Header();
    h->setTitle(text);
    return h;
}

template <typename Fn>
void bindButtonAction(brls::Button* btn, Fn fn) {
    btn->registerAction("", brls::BUTTON_A, [fn](brls::View*) {
        fn();
        return true;
    });
}
