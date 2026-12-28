"""Build the dependency-free S3LCD debugger VSIX for both desktop ports."""

import json
from pathlib import Path
from xml.sax.saxutils import escape
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "vscode"
manifest = json.loads((SOURCE / "package.json").read_text(encoding="utf-8"))
VSIX = ROOT / "builds" / f"{manifest['name']}-{manifest['version']}.vsix"


def build():
    """Write the debugger files and metadata declared in package.json."""
    VSIX.parent.mkdir(exist_ok=True)
    m = {key: escape(manifest[key], {'"': '&quot;'}) for key in
         ("name", "version", "publisher", "displayName", "description")}
    engine = escape(manifest["engines"]["vscode"], {'"': '&quot;'})
    with ZipFile(VSIX, "w", ZIP_DEFLATED) as z:
        z.writestr('[Content_Types].xml', '''<?xml version="1.0" encoding="utf-8"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
<Default Extension="vsixmanifest" ContentType="text/xml"/>
<Default Extension="json" ContentType="application/json"/>
<Default Extension="js" ContentType="application/javascript"/>
<Default Extension="py" ContentType="text/plain"/>
<Default Extension="md" ContentType="text/markdown"/>
<Default Extension="txt" ContentType="text/plain"/>
</Types>''')
        z.writestr('extension.vsixmanifest', f'''<?xml version="1.0" encoding="utf-8"?>
<PackageManifest Version="2.0.0" xmlns="http://schemas.microsoft.com/developer/vsx-schema/2011">
<Metadata>
<Identity Language="en-US" Id="{m['name']}" Version="{m['version']}" Publisher="{m['publisher']}"/>
<DisplayName>{m['displayName']}</DisplayName>
<Description xml:space="preserve">{m['description']}</Description>
<Categories>Debuggers</Categories>
<Properties><Property Id="Microsoft.VisualStudio.Code.Engine" Value="{engine}"/></Properties>
</Metadata>
<Installation><InstallationTarget Id="Microsoft.VisualStudio.Code"/></Installation>
<Dependencies/>
<Assets><Asset Type="Microsoft.VisualStudio.Code.Manifest" Path="extension/package.json" Addressable="true"/></Assets>
</PackageManifest>''')
        for file in ('runner.py', 'extension.js', 'package.json', 'README.md'):
            z.write(SOURCE / file, 'extension/' + file)
        z.write(ROOT / 'LICENSE', 'extension/LICENSE.txt')


if __name__ == "__main__":
    build()
    print(f"Created {VSIX}")
