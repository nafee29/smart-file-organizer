#!/bin/bash
# make_demo.sh - creates a "demo" folder with messy sample files for the live demo
# Usage: bash tests/make_demo.sh   then   ./organizer demo

make_sandbox() {           # build a fresh folder of sample files
    rm -rf "$BOX" "$REP"
    mkdir -p "$BOX/work/sub" "$BOX/music" "$BOX/shared" "$BOX/public"
    echo "hello"            > "$BOX/notes.txt"
    echo "second notes"     > "$BOX/work/notes.txt"
    echo "report"           > "$BOX/work/report.pdf"
    echo "img"              > "$BOX/photo.JPG"
    echo "song"             > "$BOX/music/song.mp3"
    echo "zip"              > "$BOX/backup.zip"
    echo "int main(){}"     > "$BOX/work/sub/main.c"
    echo "echo hi"          > "$BOX/deploy.sh"
    echo "#!/bin/bash"      > "$BOX/runme"
    echo "secret"           > "$BOX/server.key"
    echo "data"             > "$BOX/unknown.xyz"
    echo "comma"            > "$BOX/my file, v2.txt"
    echo "hidden"           > "$BOX/.hidden.txt"
    cp /bin/ls "$BOX/tool"
    ln -s notes.txt "$BOX/link_to_notes"
    head -c 2000000 /dev/zero > "$BOX/big.iso"     # about 2 MB -> medium
    touch -d "40 days ago" "$BOX/work/report.pdf"  # old file
    touch -d "10 days ago" "$BOX/photo.JPG"        # this month
    # wrong permissions on purpose
    chmod 777 "$BOX/deploy.sh"        # world-writable script  -> HIGH
    chmod 666 "$BOX/notes.txt"        # world-writable document -> MEDIUM
    chmod 600 "$BOX/runme"
    chmod 644 "$BOX/server.key"
    chmod 777 "$BOX/shared"           # world-writable folder
    chmod 1777 "$BOX/public"          # world-writable with sticky bit
}

BOX=demo
REP=reports
make_sandbox
echo "Created the demo folder. Now run:  ./organizer demo"
