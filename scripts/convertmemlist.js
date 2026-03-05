const fs = require('fs');


fs.open('data/memlist', 'r', (err,fd) => readFile(fd));

function decodeU32BE(buffer, offset)
{
    return buffer[offset] << 24 | buffer[offset+1] << 16 | buffer[offset+2] << 8 | buffer[offset+3];
}

function decodeU16BE(buffer, offset)
{
    return buffer[offset] << 8 | buffer[offset+1];
}

const out = [];


let done = false;
let count = 0;

function readFile(file)
{
    console.log('Reading file');
    const buffer = new Uint8Array(fs.fstatSync(file).size);
    console.log('Buffer size: '+buffer.length);

    fs.read(file,buffer,0,buffer.length,0,() => {
        while(1)
        {
            const part=buffer.slice(count*20,(count+1)*20);

            if (part[0] === 0xff)
            {
                console.log('done');
                fs.writeFileSync('memlist.inc', out.join(',\n'));
                return;
            }
            else
            {
                // console.log("Entry "+count);
                const entry = {
                    status: part[0],
                    type: part[1],
                    rankNum: part[6],
                    bankId: part[7],
                    bankOffset: decodeU32BE(part, 8),
                    packedSize: decodeU32BE(part, 12),
                    unpackedSize: decodeU32BE(part, 16)
                };
                out.push(`{${entry.status},${entry.type},${entry.rankNum},${entry.bankId},NULL,${entry.bankOffset},${entry.packedSize},${entry.unpackedSize}}`);
                count++;
            }
        }
    });
}
