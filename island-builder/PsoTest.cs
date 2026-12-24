// Debug: XML -> PSO -> XML for manifests
using CodeWalker.GameFiles;
static class PsoTest
{
    public static int Run(string xmlPath)
    {
        var doc = new System.Xml.XmlDocument(); doc.Load(xmlPath);
        var data = XmlMeta.GetData(doc, MetaFormat.PSO, "");
        File.WriteAllBytes(xmlPath + ".pso", data);
        Console.WriteLine("pso bytes: " + (data?.Length ?? -1));
        var ymf = new YmfFile(); ymf.Load(data, null);
        Console.WriteLine(MetaXml.GetXml(ymf, out string fn));
        return 0;
    }
}
