// The slide for values that have no fixed place in the template: extra data that was added to the slave.
import { Lamps, Tiles } from "./graphics";

export default function MoreValues({ points }) {
  return (
    <div className="space-y-3">
      <Tiles points={points.filter((p) => !p.BOOL)} />
      <Lamps points={points.filter((p) => p.BOOL)} />
    </div>
  );
}
