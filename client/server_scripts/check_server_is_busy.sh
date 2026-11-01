if command -v apt-get > /dev/null 2>&1; then procs="apt apt-get aptitude dpkg unattended-upgrade unattended-upgrades unattended-upgr packagekitd";\
elif command -v dnf > /dev/null 2>&1; then procs="dnf rpm packagekitd";\
elif command -v yum > /dev/null 2>&1; then procs="yum rpm packagekitd";\
elif command -v zypper > /dev/null 2>&1; then procs="zypper rpm packagekitd";\
elif command -v pacman > /dev/null 2>&1; then procs="pacman pacman-key makepkg packagekitd";\
else printf '%s\n' 'Package manager not found' 'SERVER_PROBE_UNKNOWN'; exit 1; fi;\
probe_ok=0;\
if command -v pgrep > /dev/null 2>&1; then\
    probe_ok=1;\
    for proc in $procs; do\
        if pgrep -x "$proc" > /dev/null 2>&1; then printf '%s\n' SERVER_BUSY; exit 0; else rc=$?; fi;\
        if [ "$rc" -ne 1 ]; then probe_ok=0; break; fi;\
    done;\
fi;\
if [ "$probe_ok" -eq 1 ]; then printf '%s\n' SERVER_FREE; exit 0; fi;\
if command -v ps > /dev/null 2>&1 && command -v awk > /dev/null 2>&1; then\
    if snapshot=$(ps -eo comm= 2>/dev/null); then\
        if matches=$(printf '%s\n' "$snapshot" | awk -v names="$procs" 'BEGIN { n=split(names,a," "); for(i=1;i<=n;i++) known[a[i]]=1 } { name=$1; sub(/^.*\//,"",name); if(name in known) print name }'); then\
            if [ -n "$matches" ]; then printf '%s\n' SERVER_BUSY; else printf '%s\n' SERVER_FREE; fi; exit 0;\
        fi;\
    fi;\
fi;\
printf '%s\n' SERVER_PROBE_UNKNOWN; exit 1
