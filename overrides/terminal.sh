#!/bin/bash
set -eu
cd /opt/webtop/overrides
# Keep upstream filesystem, tmux, Neovim and Git helpers only.
sed -n '1,/^# Tools/p; /^alias t=/p; /^n() /p; /^# Git/,$p' /opt/omarchy/default/bash/aliases >/etc/webtop-aliases
bash -n /etc/webtop-aliases
grep -qxF 'source /opt/webtop/overrides/bashrc' /etc/bash.bashrc ||
  echo 'source /opt/webtop/overrides/bashrc' >>/etc/bash.bashrc
# Docker does not grant the perfmon and DAC capabilities on Arch's btop.
if [[ -n $(getcap /usr/bin/btop) ]]; then
  setcap -r /usr/bin/btop
fi
